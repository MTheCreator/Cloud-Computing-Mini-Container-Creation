# Report: commands used and results

Machine: Windows + WSL2, Ubuntu 24.04.1, host `DESKTOP-H2MP8FN`, user `kawtar`, folder `~/lab_container`, cgroup v2.
Every block is the exact text copied from the terminal: the prompt lines show the commands that were typed, the lines under them are the results.
Where a section says "second terminal", the command was typed in another Ubuntu window while the container was running.

Contents: 1 Environment and build - 2 Test program - 3 Root filesystem - 4 Runtime - 5 First container - 6 Interactive shell, inside and outside - 7 Memory limit - 8 CPU limit - 9 Process limit - 10 Overlay layers - 11 /dev and user namespace - 12 Network namespace - 13 Image and run.sh - 14 Two containers - 15 Slide examples by hand - 16 nsenter - 17 Shell-only launcher - 18 All namespaces, container against host - 19 Rebuild with build.sh - 20 Shell-only launcher: namespaces and mounts

## 1. Environment and packages

cgroup v2 check (`cgroup2fs`) and the tools used (gcc, BusyBox, curl). Other values of this machine: kernel `6.18.58.1-microsoft-standard-WSL2`, `Ubuntu 24.04.1 LTS`, gcc `13.3.0-6ubuntu2~24.04.1`.

```text
kawtar@DESKTOP-H2MP8FN:~$ mkdir -p ~/lab_container && cd ~/lab_container
stat -fc %T /sys/fs/cgroup
sudo apt update && sudo apt install -y gcc busybox-static curl
cgroup2fs
Get:1 http://security.ubuntu.com/ubuntu noble-security InRelease [126 kB]
Hit:2 http://archive.ubuntu.com/ubuntu noble InRelease
Get:3 http://archive.ubuntu.com/ubuntu noble-updates InRelease [126 kB]
Get:4 http://archive.ubuntu.com/ubuntu noble-backports InRelease [126 kB]
Get:5 http://archive.ubuntu.com/ubuntu noble-updates/main amd64 Components [181 kB]
Get:6 http://security.ubuntu.com/ubuntu noble-security/main amd64 Components [46.4 kB]
Get:7 http://archive.ubuntu.com/ubuntu noble-updates/universe amd64 Components [388 kB]
Get:8 http://security.ubuntu.com/ubuntu noble-security/universe amd64 Components [76.8 kB]
Get:9 http://archive.ubuntu.com/ubuntu noble-updates/multiverse amd64 Components [940 B]
Get:10 http://archive.ubuntu.com/ubuntu noble-backports/main amd64 Components [5760 B]
Get:11 http://archive.ubuntu.com/ubuntu noble-backports/universe amd64 Components [12.6 kB]
Fetched 1090 kB in 1s (1266 kB/s)
Reading package lists... Done
Building dependency tree... Done
Reading state information... Done
110 packages can be upgraded. Run 'apt list --upgradable' to see them.
Reading package lists... Done
Building dependency tree... Done
Reading state information... Done
gcc is already the newest version (4:13.2.0-7ubuntu1).
busybox-static is already the newest version (1:1.36.1-6ubuntu3.1).
curl is already the newest version (8.5.0-2ubuntu10.16).
curl set to manually installed.
0 upgraded, 0 newly installed, 0 to remove and 110 not upgraded.
```

## 2. Test program app.c

76 lines; compiled as a static program (the warning is only a compiler remark on a buffer size). The last lines show the program run on the host: host name, high PID, whole machine visible.

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ nano app.c
kawtar@DESKTOP-H2MP8FN:~/lab_container$ wc -l app.c
gcc -Wall -static -o app app.c
./app info | head -n 5
76 app.c
app.c: In function ‘info’:
app.c:20:38: warning: ‘%s’ directive output may be truncated writing up to 255 bytes into a region of size 58 [-Wformat-truncation=]
   20 |         snprintf(p, sizeof p, "/proc/%s/cmdline", e->d_name);
      |                                      ^~
app.c:20:9: note: ‘snprintf’ output between 15 and 270 bytes into a destination of size 64
   20 |         snprintf(p, sizeof p, "/proc/%s/cmdline", e->d_name);
      |         ^~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
hostname : DESKTOP-H2MP8FN
my pid   : 2568
parent   : 334
processes visible in /proc:
      1  /sbin/init
```

## 3. Root filesystem (BusyBox + app)

A folder with the usual directories, our program, and BusyBox with its commands as links.

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ mkdir -p rootfs/{bin,app,proc,sys,dev,etc,tmp}
cp app rootfs/app/
cp "$(which busybox)" rootfs/bin/
sudo chroot rootfs /bin/busybox --install -s /bin
sudo chown -R "$(id -u):$(id -g)" rootfs
kawtar@DESKTOP-H2MP8FN:~/lab_container$ ls rootfs
ls rootfs/bin | wc -l
ls -l rootfs/bin/sh
du -sh rootfs
app  bin  dev  etc  proc  sys  tmp
272
lrwxrwxrwx 1 kawtar kawtar 12 Dec  1 11:20 rootfs/bin/sh -> /bin/busybox
2.9M    rootfs
```

## 4. The runtime mycont.c

229 lines, compiled without errors.

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ wc -l mycont.c
gcc -Wall -o mycont mycont.c && echo compiled-ok
229 mycont.c
compiled-ok
```

## 5. First container: info (PID, UTS, mount, IPC namespaces)

Inside, the program is PID 1 with parent 0, sees only itself in /proc, has host name `web1` and sees only the files of the root filesystem.

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./mycont --name=web1 --mem=100 --cpu=50 rootfs /app/app info
[runtime] container "web1", cgroup /sys/fs/cgroup/mycont-web1
[runtime] container started, host pid 2600
hostname : web1
my pid   : 1
parent   : 0
processes visible in /proc:
      1  /app/app info
files at /:
  dev
  bin
  etc
  proc
  sys
  app
  tmp
[runtime] container exited with code 0
[runtime] oom_kill 0
```

## 6. Interactive shell, inside and outside

Inside: host name `web1`, the shell is PID 1, own mounts. Second terminal (outside): the real host name and the cgroup files of the container (memory 100 MB = 104857600 bytes, CPU 50000 of 100000 us = 50 %).

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./mycont --name=web1 --mem=100 --cpu=50 rootfs /bin/sh
[runtime] container "web1", cgroup /sys/fs/cgroup/mycont-web1
[runtime] container started, host pid 2604


BusyBox v1.36.1 (Ubuntu 1:1.36.1-6ubuntu3.1) built-in shell (ash)
Enter 'help' for a list of built-in commands.

/ # hostname
web1
/ # ps
PID   USER     COMMAND
    1 0        /bin/sh
    3 0        {ps} /bin/sh
/ # ls /
app   bin   dev   etc   proc  sys   tmp
/ # cat /proc/mounts
/dev/sdd / ext4 rw,relatime,discard,errors=remount-ro,data=ordered 0 0
tmpfs /dev tmpfs rw,nosuid,relatime,size=64k,mode=755 0 0
none /dev/null devtmpfs rw,nosuid,relatime,size=4020048k,nr_inodes=1005012,mode=755 0 0
none /dev/zero devtmpfs rw,nosuid,relatime,size=4020048k,nr_inodes=1005012,mode=755 0 0
none /dev/random devtmpfs rw,nosuid,relatime,size=4020048k,nr_inodes=1005012,mode=755 0 0
none /dev/urandom devtmpfs rw,nosuid,relatime,size=4020048k,nr_inodes=1005012,mode=755 0 0
proc /proc proc rw,relatime 0 0
/ # exit
[runtime] container exited with code 0
[runtime] oom_kill 0
kawtar@DESKTOP-H2MP8FN:~$ hostname
ls /sys/fs/cgroup | grep mycont
cat /sys/fs/cgroup/mycont-web1/memory.max /sys/fs/cgroup/mycont-web1/cpu.max
DESKTOP-H2MP8FN
mycont-web1
104857600
50000 100000
```

## 7. Memory limit (OOM kill)

Memory limit 50 MB. The program holds 10, 20, 30, 40 MB and is killed by the kernel when it goes over; the runtime counts `oom_kill 1` and `dmesg` shows the kernel message.

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./mycont --name=mem1 --mem=50 --cpu=50 rootfs /app/app mem
sudo dmesg | grep -i -E 'memory cgroup|killed process' | tail -n 4
[runtime] container "mem1", cgroup /sys/fs/cgroup/mycont-mem1
[runtime] container started, host pid 2617
holding 10 MB
holding 20 MB
holding 30 MB
holding 40 MB
[runtime] container killed by signal 9
[runtime] oom_kill 1
[ 5639.313912] Memory cgroup stats for /wsl-user/distro-165/mycont-mem1:
[ 5639.314130] Memory cgroup out of memory: Killed process 2538 (app) total-vm:52272kB, anon-rss:50944kB, file-rss:592kB, shmem-rss:0kB, UID:0 pgtables:140kB oom_score_adj:0
[ 6982.334039] Memory cgroup stats for /wsl-user/distro-165/mycont-mem1:
[ 6982.334351] Memory cgroup out of memory: Killed process 2957 (app) total-vm:52272kB, anon-rss:50944kB, file-rss:624kB, shmem-rss:0kB, UID:0 pgtables:136kB oom_score_adj:0
```

## 8. CPU limit

50 % limit (cpu1) with a CPU-time budget of 15 s: it needs 30 s of wall time to use 15 s of CPU. Second terminal: `top` shows 50 % and `cpu.stat` shows the throttling.

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./mycont --name=cpu1 --cpu=50 --cpu-budget=15 rootfs /app/app cpu
[runtime] container "cpu1", cgroup /sys/fs/cgroup/mycont-cpu1
[runtime] container started, host pid 2630
computing... 0s elapsed
computing... 1s elapsed
computing... 2s elapsed
computing... 3s elapsed
computing... 4s elapsed
computing... 5s elapsed
computing... 6s elapsed
computing... 7s elapsed
computing... 8s elapsed
computing... 9s elapsed
computing... 10s elapsed
computing... 11s elapsed
computing... 12s elapsed
computing... 13s elapsed
computing... 14s elapsed
computing... 15s elapsed
computing... 16s elapsed
computing... 17s elapsed
computing... 18s elapsed
computing... 19s elapsed
computing... 20s elapsed
computing... 21s elapsed
computing... 22s elapsed
computing... 23s elapsed
computing... 24s elapsed
computing... 25s elapsed
computing... 26s elapsed
computing... 27s elapsed
computing... 28s elapsed
computing... 29s elapsed
computing... 30s elapsed
[runtime] CPU budget of 15s exceeded: killing the container
[runtime] container killed by signal 9
[runtime] oom_kill 0
kawtar@DESKTOP-H2MP8FN:~$ top -b -n 2 -d 3 -p $(pgrep -x app) | tail -n 3; cat /sys/fs/cgroup/mycont-cpu1/cpu.stat

    PID USER      PR  NI    VIRT    RES    SHR S  %CPU  %MEM     TIME+ COMMAND
   2630 root      20   0    1052    764    716 R  50.0   0.0   0:02.40 app
usage_usec 2410267
user_usec 2410267
system_usec 0
nice_usec 0
nr_periods 48
nr_throttled 48
throttled_usec 2652517
nr_bursts 0
burst_usec 0
kawtar@DESKTOP-H2MP8FN:~$ top -b -n 2 -d 3 -p $(pgrep -x app) | tail -n 3; cat /sys/fs/cgroup/mycont-cpu1/cpu.stat

    PID USER      PR  NI    VIRT    RES    SHR S  %CPU  %MEM     TIME+ COMMAND
   2630 root      20   0    1052    764    716 R  50.0   0.0   0:14.27 app
usage_usec 14278072
user_usec 14278072
system_usec 0
nice_usec 0
nr_periods 285
nr_throttled 285
throttled_usec 15931915
nr_bursts 0
burst_usec 0
```

100 % limit (cpu2) with a budget of 12 s: it runs at full speed and the watchdog stops it after 12 s. Second terminal: `top` shows 100 %.

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./mycont --name=cpu2 --cpu=100 --cpu-budget=12 rootfs /app/app cpu
[runtime] container "cpu2", cgroup /sys/fs/cgroup/mycont-cpu2
[runtime] container started, host pid 2644
computing... 0s elapsed
computing... 1s elapsed
computing... 2s elapsed
computing... 3s elapsed
computing... 4s elapsed
computing... 5s elapsed
computing... 6s elapsed
computing... 7s elapsed
computing... 8s elapsed
computing... 9s elapsed
computing... 10s elapsed
computing... 11s elapsed
computing... 12s elapsed
[runtime] CPU budget of 12s exceeded: killing the container
[runtime] container killed by signal 9
[runtime] oom_kill 0
kawtar@DESKTOP-H2MP8FN:~$ top -b -n 2 -d 3 -p $(pgrep -x app) | tail -n 3; grep -E 'nr_periods|nr_throttled|usage_usec' /sys/fs/cgroup/mycont-cpu2/cpu.stat

    PID USER      PR  NI    VIRT    RES    SHR S  %CPU  %MEM     TIME+ COMMAND
   2644 root      20   0    1052    764    716 R 100.0   0.0   0:04.41 app
usage_usec 4421791
nr_periods 45
nr_throttled 43
```

## 9. Process limit

`--pids=20`: the program can create only 19 children; `pids.current` and `pids.max` both show 20 (second terminal).

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./mycont --name=p1 --pids=20 rootfs /app/app fork
[runtime] container "p1", cgroup /sys/fs/cgroup/mycont-p1
[runtime] container started, host pid 2652
fork: Resource temporarily unavailable
created 19 children
[runtime] container exited with code 0
[runtime] oom_kill 0
kawtar@DESKTOP-H2MP8FN:~$ cat /sys/fs/cgroup/mycont-p1/pids.current /sys/fs/cgroup/mycont-p1/pids.max
20
20
```

## 10. Overlay layers (the image stays read-only)

The file written inside the container (`n`) appears only in the container's `upper` folder; `rootfs/tmp` is empty.

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./mycont --name=ov1 --overlay rootfs /bin/sh -c 'echo hi > /tmp/n; ls /tmp'
ls layers-*/upper/tmp
ls -A rootfs/tmp
[runtime] container "ov1", cgroup /sys/fs/cgroup/mycont-ov1
[runtime] overlay: the image is read-only, changes go to /home/kawtar/lab_container/layers-2676/upper
[runtime] container started, host pid 2677
n
[runtime] container exited with code 0
[runtime] oom_kill 0
[runtime] the container's changes are in /home/kawtar/lab_container/layers-2676/upper (delete /home/kawtar/lab_container/layers-2676 when done)
n
```

## 11. /dev and user namespace

The container sees only four device files. With `--userns` it is root inside (`uid=0`, map `0 1000 1`). Host view of the same kind of container: with the user namespace the process belongs to `kawtar` (u4, u6), without it to `root` (u5); u6 also shows the runtime processes owned by `root`.

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./mycont --name=d1 rootfs /bin/sh -c 'ls /dev'
sudo ./mycont --name=u1 --userns=$(id -u) rootfs /bin/sh -c 'id; cat /proc/self/uid_map'
[runtime] container "d1", cgroup /sys/fs/cgroup/mycont-d1
[runtime] container started, host pid 2683
null     random   urandom  zero
[runtime] container exited with code 0
[runtime] oom_kill 0
[runtime] container "u1", cgroup /sys/fs/cgroup/mycont-u1
[runtime] container started, host pid 2688
uid=0 gid=0
         0       1000          1
[runtime] container exited with code 0
[runtime] oom_kill 0
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./mycont --name=u4 --userns=$(id -u) rootfs /bin/sh -c 'sleep 20' > /dev/null &
sleep 2; ps -o user,pid,cmd -p $(cat /sys/fs/cgroup/mycont-u4/cgroup.procs)
wait
[1] 2711
USER         PID CMD
kawtar      2716 /bin/sh -c sleep 20
[1]+  Done                    sudo ./mycont --name=u4 --userns=$(id -u) rootfs /bin/sh -c 'sleep 20' > /dev/null
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./mycont --name=u5 rootfs /bin/sh -c 'sleep 20' > /dev/null &
sleep 2; ps -o user,pid,cmd -p $(cat /sys/fs/cgroup/mycont-u5/cgroup.procs)
wait
[1] 2719
USER         PID CMD
root        2723 /bin/sh -c sleep 20
[1]+  Done                    sudo ./mycont --name=u5 rootfs /bin/sh -c 'sleep 20' > /dev/null
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./mycont --name=u6 --userns=$(id -u) rootfs /bin/sh -c 'sleep 20' > /dev/null &
sleep 2; ps -eo user,pid,cmd | grep 'sleep 20' | grep -v grep
wait
[1] 2726
root        2726 sudo ./mycont --name=u6 --userns=1000 rootfs /bin/sh -c sleep 20
root        2729 sudo ./mycont --name=u6 --userns=1000 rootfs /bin/sh -c sleep 20
root        2730 ./mycont --name=u6 --userns=1000 rootfs /bin/sh -c sleep 20
kawtar      2731 /bin/sh -c sleep 20
[1]+  Done                    sudo ./mycont --name=u6 --userns=$(id -u) rootfs /bin/sh -c 'sleep 20' > /dev/null
```

## 12. Network namespace

Container started with `--net=none` (only a down `lo`). From a second terminal a virtual cable (veth pair) was created, one end moved into the container and given the address 10.0.0.2. Inside: own interface `vc`, own IP, own routing table; ping to the host works; the Internet (8.8.8.8) is unreachable because there is no default route.

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./mycont --name=net1 --net=none rootfs /bin/sh
ifconfig -a
[runtime] container "net1", cgroup /sys/fs/cgroup/mycont-net1
[runtime] container started, host pid 2738


BusyBox v1.36.1 (Ubuntu 1:1.36.1-6ubuntu3.1) built-in shell (ash)
Enter 'help' for a list of built-in commands.

/ # ifconfig -a
lo        Link encap:Local Loopback
          LOOPBACK  MTU:65536  Metric:1
          RX packets:0 errors:0 dropped:0 overruns:0 frame:0
          TX packets:0 errors:0 dropped:0 overruns:0 carrier:0
          collisions:0 txqueuelen:1000
          RX bytes:0 (0.0 B)  TX bytes:0 (0.0 B)

/ # ifconfig
vc        Link encap:Ethernet  HWaddr C2:C0:42:6A:62:F4
          inet addr:10.0.0.2  Bcast:0.0.0.0  Mask:255.255.255.0
          inet6 addr: fe80::c0c0:42ff:fe6a:62f4/64 Scope:Link
          UP BROADCAST RUNNING MULTICAST  MTU:1500  Metric:1
          RX packets:4 errors:0 dropped:0 overruns:0 frame:0
          TX packets:13 errors:0 dropped:0 overruns:0 carrier:0
          collisions:0 txqueuelen:1000
          RX bytes:280 (280.0 B)  TX bytes:1006 (1006.0 B)

/ # ping -c 2 10.0.0.1
PING 10.0.0.1 (10.0.0.1): 56 data bytes
64 bytes from 10.0.0.1: seq=0 ttl=64 time=0.141 ms
64 bytes from 10.0.0.1: seq=1 ttl=64 time=0.067 ms

--- 10.0.0.1 ping statistics ---
2 packets transmitted, 2 packets received, 0% packet loss
round-trip min/avg/max = 0.067/0.104/0.141 ms
/ # ping -c 1 8.8.8.8
PING 8.8.8.8 (8.8.8.8): 56 data bytes
ping: sendto: Network is unreachable
/ # ifconfig
vc        Link encap:Ethernet  HWaddr C2:C0:42:6A:62:F4
          inet addr:10.0.0.2  Bcast:0.0.0.0  Mask:255.255.255.0
          inet6 addr: fe80::c0c0:42ff:fe6a:62f4/64 Scope:Link
          UP BROADCAST RUNNING MULTICAST  MTU:1500  Metric:1
          RX packets:8 errors:0 dropped:0 overruns:0 frame:0
          TX packets:19 errors:0 dropped:0 overruns:0 carrier:0
          collisions:0 txqueuelen:1000
          RX bytes:560 (560.0 B)  TX bytes:1426 (1.3 KiB)

/ # route -n
Kernel IP routing table
Destination     Gateway         Genmask         Flags Metric Ref    Use Iface
10.0.0.0        0.0.0.0         255.255.255.0   U     0      0        0 vc
/ # ping -c 2 10.0.0.1
PING 10.0.0.1 (10.0.0.1): 56 data bytes
64 bytes from 10.0.0.1: seq=0 ttl=64 time=0.105 ms
64 bytes from 10.0.0.1: seq=1 ttl=64 time=0.172 ms

--- 10.0.0.1 ping statistics ---
2 packets transmitted, 2 packets received, 0% packet loss
round-trip min/avg/max = 0.105/0.138/0.172 ms
/ # ping -c 1 8.8.8.8
PING 8.8.8.8 (8.8.8.8): 56 data bytes
ping: sendto: Network is unreachable
/ #
/ # exit
[runtime] container exited with code 1
[runtime] oom_kill 0
```

Second terminal (host side): the commands that created the cable and the ping from the host to the container, then the host interfaces and routes.

```text
kawtar@DESKTOP-H2MP8FN:~$ N=2738
sudo ip link add vh type veth peer name vc
sudo ip link set vc netns $N
sudo ip addr add 10.0.0.1/24 dev vh && sudo ip link set vh up
sudo nsenter -t $N -n ip addr add 10.0.0.2/24 dev vc
sudo nsenter -t $N -n ip link set vc up
ping -c 2 10.0.0.2
[sudo] password for kawtar:
PING 10.0.0.2 (10.0.0.2) 56(84) bytes of data.
64 bytes from 10.0.0.2: icmp_seq=1 ttl=64 time=0.640 ms
64 bytes from 10.0.0.2: icmp_seq=2 ttl=64 time=0.146 ms

--- 10.0.0.2 ping statistics ---
2 packets transmitted, 2 received, 0% packet loss, time 1115ms
rtt min/avg/max/mdev = 0.146/0.393/0.640/0.247 ms
kawtar@DESKTOP-H2MP8FN:~$ ip -br addr
ip route
lo               UNKNOWN        127.0.0.1/8 10.255.255.254/32 ::1/128
eth0             UP             10.50.22.155/21 fe80::8e00:d3f4:49e6:a48/64
eth1             DOWN
eth2             DOWN
loopback0        UP
eth3             DOWN
vh@if11          UP             10.0.0.1/24
default via 10.50.16.1 dev eth0 proto kernel metric 45 onlink
10.0.0.0/24 dev vh proto kernel scope link src 10.0.0.1
10.50.16.0/21 dev eth0 proto kernel scope link metric 301
10.50.16.1 dev eth0 proto kernel scope link metric 45
```

## 13. Image and run.sh

The image is one tar file with `rootfs` and a `config` file; `run.sh` reads the config and starts the container. First the config and the image, then the script (31 lines), then a run with the settings of the config (CPU budget of 5 s stops it), then runs with a command given on the command line.

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ cat > config <<'EOF'
CMD=/app/app cpu
MEM=100
CPU=50
BUDGET=5
NET=none
OVERLAY=yes
USERNS=yes
EOF
cat config
CMD=/app/app cpu
MEM=100
CPU=50
BUDGET=5
NET=none
OVERLAY=yes
USERNS=yes
kawtar@DESKTOP-H2MP8FN:~/lab_container$ tar -cf myapp.img rootfs config
ls -lh myapp.img
tar -tf myapp.img | head -n 5
-rw-r--r-- 1 kawtar kawtar 3.0M Dec  1 11:43 myapp.img
rootfs/
rootfs/dev/
rootfs/bin/
rootfs/bin/dirname
rootfs/bin/more
kawtar@DESKTOP-H2MP8FN:~/lab_container$ wc -l run.sh
chmod +x run.sh
31 run.sh
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./run.sh myapp.img
[run] image=myapp.img cmd=/app/app cpu opts= --mem=100 --cpu=50 --cpu-budget=5 --net=none --overlay --userns=1000
[runtime] container "mycontainer", cgroup /sys/fs/cgroup/mycont-2861
[runtime] overlay: the image is read-only, changes go to /home/kawtar/lab_container/layers-2861/upper
[runtime] container started, host pid 2862
computing... 0s elapsed
computing... 1s elapsed
computing... 2s elapsed
computing... 3s elapsed
computing... 4s elapsed
computing... 5s elapsed
computing... 6s elapsed
computing... 7s elapsed
computing... 8s elapsed
computing... 9s elapsed
computing... 10s elapsed
[runtime] CPU budget of 5s exceeded: killing the container
[runtime] container killed by signal 9
[runtime] oom_kill 0
[runtime] the container's changes are in /home/kawtar/lab_container/layers-2861/upper (delete /home/kawtar/lab_container/layers-2861 when done)
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./run.sh myapp.img /app/app info
sudo ./run.sh myapp.img /bin/sh
[run] image=myapp.img cmd=/app/app info opts= --mem=100 --cpu=50 --cpu-budget=5 --net=none --overlay --userns=1000
[runtime] container "mycontainer", cgroup /sys/fs/cgroup/mycont-2903
[runtime] overlay: the image is read-only, changes go to /home/kawtar/lab_container/layers-2903/upper
[runtime] container started, host pid 2904
hostname : mycontainer
my pid   : 1
parent   : 0
processes visible in /proc:
      1  /app/app info
files at /:
  dev
  bin
  etc
  proc
  sys
  app
  tmp
[runtime] container exited with code 0
[runtime] oom_kill 0
[runtime] the container's changes are in /home/kawtar/lab_container/layers-2903/upper (delete /home/kawtar/lab_container/layers-2903 when done)
[run] image=myapp.img cmd=/bin/sh opts= --mem=100 --cpu=50 --cpu-budget=5 --net=none --overlay --userns=1000
[runtime] container "mycontainer", cgroup /sys/fs/cgroup/mycont-2945
[runtime] overlay: the image is read-only, changes go to /home/kawtar/lab_container/layers-2945/upper
[runtime] container started, host pid 2946


BusyBox v1.36.1 (Ubuntu 1:1.36.1-6ubuntu3.1) built-in shell (ash)
Enter 'help' for a list of built-in commands.

/ # echo "written in container 2" > /tmp/note.txt
/ # ls /tmp
note.txt
/ # exit
[runtime] container exited with code 0
[runtime] oom_kill 0
[runtime] the container's changes are in /home/kawtar/lab_container/layers-2945/upper (delete /home/kawtar/lab_container/layers-2945 when done)
```

Layers left by the runs, and the file written in container 2 found in its layer:

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ ls -d layers-*
sudo cat layers-*/upper/tmp/note.txt
ls -A rootfs/tmp
layers-2676  layers-2861  layers-2903  layers-2945
written in container 2
```

## 14. Two containers from one image at the same time

Two cgroups, two processes owned by `kawtar` (host pids 3037 and 3038); inside, each one is PID 1 on host `mycontainer`.

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./run.sh myapp.img /bin/sh -c 'echo "I am $$ on $(hostname)"; sleep 30' &
sudo ./run.sh myapp.img /bin/sh -c 'echo "I am $$ on $(hostname)"; sleep 30' &
sleep 4
ls /sys/fs/cgroup | grep mycont
ps -eo user,pid,cmd | grep '^kawtar.*sh -c echo' | grep -v grep
wait
[1] 2956
[2] 2957
[run] image=myapp.img cmd=/bin/sh -c echo "I am $$ on $(hostname)"; sleep 30 opts= --mem=100 --cpu=50 --cpu-budget=5 --net=none --overlay --userns=1000
[run] image=myapp.img cmd=/bin/sh -c echo "I am $$ on $(hostname)"; sleep 30 opts= --mem=100 --cpu=50 --cpu-budget=5 --net=none --overlay --userns=1000
[runtime] container "mycontainer", cgroup /sys/fs/cgroup/mycont-3035
[runtime] container "mycontainer", cgroup /sys/fs/cgroup/mycont-3036
[runtime] overlay: the image is read-only, changes go to /home/kawtar/lab_container/layers-3035/upper
[runtime] overlay: the image is read-only, changes go to /home/kawtar/lab_container/layers-3036/upper
[runtime] container started, host pid 3037
[runtime] container started, host pid 3038
I am 1 on mycontainer
I am 1 on mycontainer
mycont-3035
mycont-3036
kawtar      3037 /bin/sh -c echo "I am $$ on $(hostname)"; sleep 30
kawtar      3038 /bin/sh -c echo "I am $$ on $(hostname)"; sleep 30
[runtime] container exited with code 0
[runtime] oom_kill 0
[runtime] the container's changes are in /home/kawtar/lab_container/layers-3035/upper (delete /home/kawtar/lab_container/layers-3035 when done)
[runtime] container exited with code 0
[runtime] oom_kill 0
[runtime] the container's changes are in /home/kawtar/lab_container/layers-3036/upper (delete /home/kawtar/lab_container/layers-3036 when done)
[1]-  Done                    sudo ./run.sh myapp.img /bin/sh -c 'echo "I am $$ on $(hostname)"; sleep 30'
[2]+  Done                    sudo ./run.sh myapp.img /bin/sh -c 'echo "I am $$ on $(hostname)"; sleep 30'
```

## 15. Slide examples #1 to #4 by hand

#1 create the cgroup folder, #2 memory limit of 50 MB (`52428800`) and a process killed when it exceeds it (`oom_kill 1`), #3 CPU limit 50000/100000 with `top` showing about 50 %, and #4 a new PID namespace (`ps -ef` shows only `bash` and `ps`; the host has 31 processes).

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo mkdir /sys/fs/cgroup/M311_memoryContainer
ls /sys/fs/cgroup/M311_memoryContainer | head -n 12
cat /sys/fs/cgroup/M311_memoryContainer/memory.max
cgroup.controllers
cgroup.events
cgroup.freeze
cgroup.kill
cgroup.max.depth
cgroup.max.descendants
cgroup.pressure
cgroup.procs
cgroup.stat
cgroup.stat.local
cgroup.subtree_control
cgroup.threads
max
kawtar@DESKTOP-H2MP8FN:~/lab_container$ echo 50M | sudo tee /sys/fs/cgroup/M311_memoryContainer/memory.max
cat /sys/fs/cgroup/M311_memoryContainer/memory.max
echo "50000 100000" | sudo tee /sys/fs/cgroup/M311_memoryContainer/cpu.max
50M
52428800
50000 100000
kawtar@DESKTOP-H2MP8FN:~/lab_container$ echo 0 | sudo tee /sys/fs/cgroup/M311_memoryContainer/memory.swap.max
sudo sh -c 'echo $$ > /sys/fs/cgroup/M311_memoryContainer/cgroup.procs; exec tail /dev/zero'
cat /sys/fs/cgroup/M311_memoryContainer/memory.events
0
Killed
low 0
high 0
max 60
oom 1
oom_kill 1
oom_group_kill 0
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo sh -c 'echo $$ > /sys/fs/cgroup/M311_memoryContainer/cgroup.procs; exec sh -c "while :; do :; done"' &
sleep 3
top -b -n 2 -d 3 -p $(head -n 1 /sys/fs/cgroup/M311_memoryContainer/cgroup.procs) | tail -n 2
grep -E 'nr_periods|nr_throttled|usage_usec' /sys/fs/cgroup/M311_memoryContainer/cpu.stat
echo 1 | sudo tee /sys/fs/cgroup/M311_memoryContainer/cgroup.kill
[1] 3071
    PID USER      PR  NI    VIRT    RES    SHR S  %CPU  %MEM     TIME+ COMMAND
   3074 root      20   0    2812   1844   1744 R  50.2   0.0   0:03.14 sh
usage_usec 3185240
nr_periods 66
nr_throttled 62
1
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo rmdir /sys/fs/cgroup/M311_memoryContainer
[1]+  Killed                  sudo sh -c 'echo $$ > /sys/fs/cgroup/M311_memoryContainer/cgroup.procs; exec sh -c "while :; do :; done"'
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo unshare --pid --fork --mount-proc --uts bash
root@DESKTOP-H2MP8FN:/home/kawtar/lab_container# ps -ef
hostname web1
hostname
exit
UID          PID    PPID  C STIME TTY          TIME CMD
root           1       0  0 11:50 pts/2    00:00:00 bash
root           8       1  0 11:51 pts/2    00:00:00 ps -ef
web1
exit
kawtar@DESKTOP-H2MP8FN:~/lab_container$ hostname
ps -ef | wc -l
DESKTOP-H2MP8FN
31
```

## 16. nsenter: entering a running container

The container shell is host pid 3110; a second shell entered it with `nsenter` and appears inside as PID 2 (`ps` shows PIDs 1, 2 and 4).

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./mycont --name=nsx --mem=100 --cpu=50 rootfs /bin/sh
[runtime] container "nsx", cgroup /sys/fs/cgroup/mycont-nsx
[runtime] container started, host pid 3110


BusyBox v1.36.1 (Ubuntu 1:1.36.1-6ubuntu3.1) built-in shell (ash)
Enter 'help' for a list of built-in commands.

/ # hostname
nsx
/ # ps
PID   USER     COMMAND
    1 0        /bin/sh
    2 0        /bin/sh
    4 0        {ps} /bin/sh
/ # ls /
app   bin   dev   etc   proc  sys   tmp
/ # exit
[runtime] container exited with code 0
[runtime] oom_kill 0
kawtar@DESKTOP-H2MP8FN:~$ ps -o pid,cmd -C sh
    PID CMD
   3110 /bin/sh
kawtar@DESKTOP-H2MP8FN:~$ N=3110
sudo nsenter -t $N -p -u -m -i -n /bin/sh


BusyBox v1.36.1 (Ubuntu 1:1.36.1-6ubuntu3.1) built-in shell (ash)
Enter 'help' for a list of built-in commands.

```

## 17. Shell-only launcher mini_container.sh

The same container made only with shell tools (`unshare`, `chroot`, cgroup files); 20 lines. Interactive run (host name `web1`, its cgroup removed at exit: `clean`). The final `src/mini_container.sh` has the same 20 lines except the last one: `rmdir "$CG"` was replaced by a loop that retries the `rmdir` (the CPU run below used that final version).

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ cat > mini_container.sh <<'EOF'
#!/bin/bash
# usage: sudo ./mini_container.sh NAME MEM_MB CPU_PERCENT [command...]
NAME=$1; MEM=$2; CPU=$3
[ $# -ge 3 ] || { echo "usage: sudo $0 NAME MEM_MB CPU_PERCENT [command...]"; exit 1; }
shift 3
CMD=${*:-/bin/sh}
ROOT=rootfs
CG=/sys/fs/cgroup/mini-$NAME

echo "+cpu +memory +pids" > /sys/fs/cgroup/cgroup.subtree_control
mkdir "$CG" || exit 1
echo $((MEM * 1024 * 1024)) > "$CG/memory.max"
echo 0 > "$CG/memory.swap.max"
echo "$((CPU * 1000)) 100000" > "$CG/cpu.max"
echo "[mini] $NAME: ${MEM} MB, ${CPU}% CPU, cgroup $CG"

( echo $BASHPID > "$CG/cgroup.procs"
  exec unshare --pid --fork --mount-proc="$PWD/$ROOT/proc" --uts --mount --ipc \
    chroot "$ROOT" /bin/sh -c "hostname $NAME; exec $CMD" )
rmdir "$CG"
EOF
wc -l mini_container.sh
20 mini_container.sh
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./mini_container.sh web1 100 50
[mini] web1: 100 MB, 50% CPU, cgroup /sys/fs/cgroup/mini-web1


BusyBox v1.36.1 (Ubuntu 1:1.36.1-6ubuntu3.1) built-in shell (ash)
Enter 'help' for a list of built-in commands.

/ # hostname
web1
/ # ps
PID   USER     COMMAND
    1 0        /bin/sh
    4 0        {ps} /bin/sh
/ # ls /
app   bin   dev   etc   proc  sys   tmp
/ # exit
kawtar@DESKTOP-H2MP8FN:~/lab_container$ ls /sys/fs/cgroup | grep mini || echo "clean"
clean
```

Memory limit of 50 MB (killed, `dmesg` lines):

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./mini_container.sh m1 50 50 /app/app mem
sudo dmesg | grep -i 'memory cgroup out' | tail -n 2
[mini] m1: 50 MB, 50% CPU, cgroup /sys/fs/cgroup/mini-m1
holding 10 MB
holding 20 MB
holding 30 MB
holding 40 MB
unshare: sigprocmask unblock failed: Invalid argument
[ 8408.828560] Memory cgroup out of memory: Killed process 3427 (tail) total-vm:54004kB, anon-rss:50944kB, file-rss:1692kB, shmem-rss:0kB, UID:0 pgtables:152kB oom_score_adj:0
[ 8800.453278] Memory cgroup out of memory: Killed process 3517 (app) total-vm:52272kB, anon-rss:50688kB, file-rss:80kB, shmem-rss:0kB, UID:0 pgtables:140kB oom_score_adj:0
```

CPU limit of 50 % (`top` shows 49.8 %), then the container is stopped and the cgroup is removed (`clean`):

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ sudo ./mini_container.sh c1 100 50 /app/app cpu > /dev/null &
sleep 4
top -b -n 2 -d 3 -p $(pgrep -x app) | tail -n 2
echo 1 | sudo tee /sys/fs/cgroup/mini-c1/cgroup.kill
sleep 2; ls /sys/fs/cgroup | grep mini || echo "clean"
[1] 3193
    PID USER      PR  NI    VIRT    RES    SHR S  %CPU  %MEM     TIME+ COMMAND
   3199 root      20   0    1052    736    684 R  49.8   0.0   0:03.62 app
1
./mini_container.sh: line 19:  3198 Killed                  ( echo $BASHPID > "$CG/cgroup.procs"; exec unshare --pid --fork --mount-proc="$PWD/$ROOT/proc" --uts --mount --ipc chroot "$ROOT" /bin/sh -c "hostname $NAME; exec $CMD" )
[1]+  Done                    sudo ./mini_container.sh c1 100 50 /app/app cpu > /dev/null
clean
```

## 18. All namespaces: container against host

A container is started (terminal 1) and the namespaces, the process list and the mounts are listed inside it. The same namespace listing, the number of processes and the first mounts are listed on the host (terminal 2, while the container ran). Inside the container the numbers of `ipc`, `mnt`, `pid` and `uts` are different from the host; `net`, `user`, `time` and `cgroup` are the same because this run did not use `--net=none`, `--userns` or a cgroup namespace.

Terminal 1 (inside the container):

```text
kawtar@DESKTOP-H2MP8FN:~/lab_container$ # terminal 1: start a container
sudo ./mycont --name=ns2 --mem=100 --cpu=50 rootfs /bin/sh
# inside it:
ls -l /proc/self/ns
ps
cat /proc/mounts
[runtime] container "ns2", cgroup /sys/fs/cgroup/mycont-ns2
[runtime] container started, host pid 3242


BusyBox v1.36.1 (Ubuntu 1:1.36.1-6ubuntu3.1) built-in shell (ash)
Enter 'help' for a list of built-in commands.

/ # ls -l /proc/self/ns
total 0
lrwxrwxrwx    1 0        0                0 Dec  1 12:14 cgroup -> cgroup:[4026532216]
lrwxrwxrwx    1 0        0                0 Dec  1 12:14 ipc -> ipc:[4026532230]
lrwxrwxrwx    1 0        0                0 Dec  1 12:14 mnt -> mnt:[4026532228]
lrwxrwxrwx    1 0        0                0 Dec  1 12:14 net -> net:[4026531833]
lrwxrwxrwx    1 0        0                0 Dec  1 12:14 pid -> pid:[4026532231]
lrwxrwxrwx    1 0        0                0 Dec  1 12:14 pid_for_children -> pid:[4026532231]
lrwxrwxrwx    1 0        0                0 Dec  1 12:14 time -> time:[4026531834]
lrwxrwxrwx    1 0        0                0 Dec  1 12:14 time_for_children -> time:[4026531834]
lrwxrwxrwx    1 0        0                0 Dec  1 12:14 user -> user:[4026531837]
lrwxrwxrwx    1 0        0                0 Dec  1 12:14 uts -> uts:[4026532229]
/ # ps
PID   USER     COMMAND
    1 0        /bin/sh
    3 0        {ps} /bin/sh
/ # cat /proc/mounts
/dev/sdd / ext4 rw,relatime,discard,errors=remount-ro,data=ordered 0 0
tmpfs /dev tmpfs rw,nosuid,relatime,size=64k,mode=755 0 0
none /dev/null devtmpfs rw,nosuid,relatime,size=4020048k,nr_inodes=1005012,mode=755 0 0
none /dev/zero devtmpfs rw,nosuid,relatime,size=4020048k,nr_inodes=1005012,mode=755 0 0
none /dev/random devtmpfs rw,nosuid,relatime,size=4020048k,nr_inodes=1005012,mode=755 0 0
none /dev/urandom devtmpfs rw,nosuid,relatime,size=4020048k,nr_inodes=1005012,mode=755 0 0
proc /proc proc rw,relatime 0 0
/ #
```

Terminal 2 (host):

```text
kawtar@DESKTOP-H2MP8FN:~$ # terminal 2, on the host, while the container runs:
ls -l /proc/self/ns
ps -e | wc -l
head -n 5 /proc/mounts
total 0
lrwxrwxrwx 1 kawtar kawtar 0 Dec  1 12:13 cgroup -> 'cgroup:[4026532216]'
lrwxrwxrwx 1 kawtar kawtar 0 Dec  1 12:13 ipc -> 'ipc:[4026532205]'
lrwxrwxrwx 1 kawtar kawtar 0 Dec  1 12:13 mnt -> 'mnt:[4026532217]'
lrwxrwxrwx 1 kawtar kawtar 0 Dec  1 12:13 net -> 'net:[4026531833]'
lrwxrwxrwx 1 kawtar kawtar 0 Dec  1 12:13 pid -> 'pid:[4026532219]'
lrwxrwxrwx 1 kawtar kawtar 0 Dec  1 12:13 pid_for_children -> 'pid:[4026532219]'
lrwxrwxrwx 1 kawtar kawtar 0 Dec  1 12:13 time -> 'time:[4026531834]'
lrwxrwxrwx 1 kawtar kawtar 0 Dec  1 12:13 time_for_children -> 'time:[4026531834]'
lrwxrwxrwx 1 kawtar kawtar 0 Dec  1 12:13 user -> 'user:[4026531837]'
lrwxrwxrwx 1 kawtar kawtar 0 Dec  1 12:13 uts -> 'uts:[4026532218]'
36
none /usr/lib/modules/6.18.58.1-microsoft-standard-WSL2 overlay rw,nosuid,nodev,noatime,lowerdir=/modules/6.18.58.1-microsoft-standard-WSL2/modules,upperdir=/lib/modules/6.18.58.1-microsoft-standard-WSL2/rw/upper,workdir=/lib/modules/6.18.58.1-microsoft-standard-WSL2/rw/work,uuid=on 0 0
/dev/sdb /usr/src/linux-headers-6.18.58.1-microsoft-standard-WSL2 ext4 ro,relatime 0 0
none /mnt/wsl tmpfs rw,relatime 0 0
drivers /usr/lib/wsl/drivers 9p ro,nosuid,nodev,noatime,aname=drivers;fmask=222;dmask=222,cache=0x5,access=client,msize=65536,trans=fd,rfd=8,wfd=8 0 0
/dev/sdd / ext4 rw,relatime,discard,errors=remount-ro,data=ordered 0 0
kawtar@DESKTOP-H2MP8FN:~$
```

Comparison:

| Namespace | Host | Container | Different? |
|---|---|---|---|
| ipc | 4026532205 | 4026532230 | yes |
| mnt | 4026532217 | 4026532228 | yes |
| pid | 4026532219 | 4026532231 | yes |
| uts | 4026532218 | 4026532229 | yes |
| net | 4026531833 | 4026531833 | no (not requested in this run; `--net=none` gives it its own, see section 12) |
| user | 4026531837 | 4026531837 | no (not requested in this run; `--userns` gives it its own, see section 11) |

Processes: 36 on the host, 2 in the container (`/bin/sh` as PID 1 and `ps`). Mounts: the host has the WSL mounts (`/usr/lib/modules/...`, `/mnt/wsl`, `/usr/lib/wsl/drivers`, ...); the container has only its own root, a small `/dev` and `/proc`.

## 19. Rebuild from scratch with build.sh (fresh folder)

The sources were unpacked from the archive into a new folder and `build.sh` rebuilt everything: programs, root filesystem and image. It ends with `build finished`.

```text
kawtar@DESKTOP-H2MP8FN:~$ mkdir ~/test_build && cd ~/test_build
tar -xzf /mnt/c/Users/kawta/Downloads/lab_container_mini_container.tar.gz --strip-components=2 lab_container_mini_container/src
ls
bash build.sh
app.c  build.sh  config  mini_container.sh  mycont.c  run.sh
Reading package lists... Done
Building dependency tree... Done
Reading state information... Done
gcc is already the newest version (4:13.2.0-7ubuntu1).
busybox-static is already the newest version (1:1.36.1-6ubuntu3.1).
0 upgraded, 0 newly installed, 0 to remove and 110 not upgraded.
app.c: In function ‘info’:
app.c:20:38: warning: ‘%s’ directive output may be truncated writing up to 255 bytes into a region of size 58 [-Wformat-truncation=]
   20 |         snprintf(p, sizeof p, "/proc/%s/cmdline", e->d_name);
      |                                      ^~
app.c:20:9: note: ‘snprintf’ output between 15 and 270 bytes into a destination of size 64
   20 |         snprintf(p, sizeof p, "/proc/%s/cmdline", e->d_name);
      |         ^~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
-rw-r--r-- 1 kawtar kawtar 3.0M Dec  1 12:18 myapp.img
build finished
kawtar@DESKTOP-H2MP8FN:~/test_build$
```

## 20. Shell-only launcher: namespaces and mounts

`mini_container.sh` (`unshare` + `chroot`) in the freshly built folder. Inside: host name `web1`, own namespaces, and a mount table with only `/proc` (the mounts of the host lie outside the new root, so they are not visible; `chroot` does not hide them as strongly as the `pivot_root` of `mycont`, which also unmounts the old root). After `exit` the cgroup folder is gone (`clean`).

```text
kawtar@DESKTOP-H2MP8FN:~/test_build$ sudo ./mini_container.sh web1 100 50
[mini] web1: 100 MB, 50% CPU, cgroup /sys/fs/cgroup/mini-web1


BusyBox v1.36.1 (Ubuntu 1:1.36.1-6ubuntu3.1) built-in shell (ash)
Enter 'help' for a list of built-in commands.

/ # hostname
web1
/ # ls -l /proc/self/ns
total 0
lrwxrwxrwx    1 0        0                0 Dec  1 12:18 cgroup -> cgroup:[4026532216]
lrwxrwxrwx    1 0        0                0 Dec  1 12:18 ipc -> ipc:[4026532230]
lrwxrwxrwx    1 0        0                0 Dec  1 12:18 mnt -> mnt:[4026532228]
lrwxrwxrwx    1 0        0                0 Dec  1 12:18 net -> net:[4026531833]
lrwxrwxrwx    1 0        0                0 Dec  1 12:18 pid -> pid:[4026532231]
lrwxrwxrwx    1 0        0                0 Dec  1 12:18 pid_for_children -> pid:[4026532231]
lrwxrwxrwx    1 0        0                0 Dec  1 12:18 time -> time:[4026531834]
lrwxrwxrwx    1 0        0                0 Dec  1 12:18 time_for_children -> time:[4026531834]
lrwxrwxrwx    1 0        0                0 Dec  1 12:18 user -> user:[4026531837]
lrwxrwxrwx    1 0        0                0 Dec  1 12:18 uts -> uts:[4026532229]
/ # cat /proc/mounts
proc /proc proc rw,nosuid,nodev,noexec,relatime 0 0
/ # exit
kawtar@DESKTOP-H2MP8FN:~/test_build$ ls /sys/fs/cgroup | grep mini || echo "clean"
clean
kawtar@DESKTOP-H2MP8FN:~/test_build$
```

Note: the `ipc`, `mnt`, `pid` and `uts` numbers differ from the host values of section 18 (`4026532205`, `4026532217`, `4026532219`, `4026532218`). They equal the numbers of the container in section 18 only because the kernel reuses a number after the earlier container has ended; the two containers did not run at the same time.
