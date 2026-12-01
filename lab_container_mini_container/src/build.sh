#!/bin/bash
# Builds the programs, the BusyBox root filesystem and the image (no Alpine).
# Run it as your normal user, inside the folder that holds the files:  bash build.sh
set -e
sudo apt install -y gcc busybox-static

# 1. the two programs
gcc -Wall -static -o app app.c          # test program (static: needs no libraries inside the container)
gcc -Wall -o mycont mycont.c            # our container runtime
chmod +x run.sh mini_container.sh

# 2. the root filesystem: BusyBox + our app
sudo rm -rf rootfs myapp.img
mkdir -p rootfs/{bin,app,proc,sys,dev,etc,tmp}
cp app rootfs/app/
cp "$(which busybox)" rootfs/bin/
sudo chroot rootfs /bin/busybox --install -s /bin     # sh, ls, ps, ... as links to busybox
sudo chown -R "$(id -u):$(id -g)" rootfs              # needed by the user namespace

# 3. the image: rootfs + config in one tar file
tar -cf myapp.img rootfs config
ls -lh myapp.img
echo "build finished"
