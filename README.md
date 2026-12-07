# QNX 8.0 from an Apple Silicon Mac: cross-compile with qcc, run on QEMU

*A hands-on tutorial for the QNX Global Hackathon 2026. Tested end to end on 7 December 2026 on a
MacBook with an Apple M5 chip, macOS 26.6, QNX SDP 8.0, QEMU 11.1.3, colima 0.10.3. Other M-series
chips and Docker Desktop were not tested.*

The QNX SDP 8.0 host tools (the `qcc` compiler and friends) exist for 64-bit Linux and Windows
only. QNX's own guide, [How to Use macOS to Develop for QNX 8.0](https://qnx.software/en/blog/2026/how-to-use-macos-to-develop-for-qnx)
(with the [docker-mac](https://gitlab.com/qnx/projects/docker-mac) repository), builds in a Linux
container and installs the SDP with the QNX Software Center for macOS. When we tried (19 November
2026), the download page only offered the Software Center 2.0.4 for Linux and Windows hosts.

This tutorial goes the rest of the way on an M-series Mac, without an x86 PC, without a cloud
machine, and without the macOS Software Center:

1. an x86_64 Linux build container on the Mac, through Rosetta (colima + Docker);
2. QNX SDP 8.0 installed in it with the **command-line** QNX Software Center;
3. a **QNX 8.0 target running on the Mac in QEMU**;
4. a small program that uses **QNX native message passing**, compiled on the Mac, copied to the
   target and run there;
5. the same exchange between **two separate processes** that find each other by name.

**What you'll learn:** the host-tools workaround, the headless Software Center, `qcc` targets, booting
the QNX Quick Start image, send-receive-reply between two threads, then between two processes
with `name_attach` and `name_open`.
**What you'll need:** an Apple Silicon Mac with 16 GB of memory, Homebrew, a free myQNX account.

**Video walkthrough (2 min 12 s):** [youtu.be/nJddvQj9jGM](https://youtu.be/nJddvQj9jGM), every step with
the real terminal output (synthetic narration).

At the end, the target prints:

```
running on QNX 8.0.0 (x86pc)
reply: server (pid 4616218, tid 1) got: hello from an Apple Silicon Mac
reply: server (pid 4616218, tid 1) got: bye
```

**Time:** about 1 h 30: roughly 70 minutes of downloads and installs (the SDP alone took 21 minutes
here) and 20 minutes of commands.
**Disk:** about 55 GB free, measured with `du`: the SDP is 3.6 GB, the Quick Start image arrives as
2.4 GB of archives that unpack to a 47 GB disk file (`disk-qemu`). Add a few GB for the container.
**Memory:** 16 GB is enough if you run the build container and QEMU one after the other.

The files used below are in [`files/`](files/). The terminal images are the real output of the
test run of 7 December 2026; only the user name and the work-folder path were changed to match the
commands in the text.

---

## 1. Get a free QNX licence (in the browser)

1. Create a myQNX account at qnx.com. At sign-up, a suggested username containing `@` was rejected
   without a clear error; a name with letters and digits went through. Wait for the activation
   e-mail before trying to log in. Later, `-myqnx.user` is the login that works on qnx.com.
2. Request the free non-commercial licence: [QNX Everywhere](https://qnx.software/en/developers/get-started/qnx-everywhere).
3. In the myQNX **License Manager**, open your licence by clicking its serial number. The *Summary*
   tab shows the **License Key**. Keep it for step 3. Do not paste it anywhere public.
4. Download the **Linux** installer of the QNX Software Center (`qnx-setup-2.0.4-…-linux.run`, about
   100 MB) from the QNX Everywhere download page. The download is only allowed once the licence is
   deployed to your account.

## 2. An x86_64 Linux build container on the Mac

QNX SDP 8.0 supports Ubuntu 22.04 hosts. We run one in a container, translated by Rosetta.

```bash
brew install colima docker qemu
# a separate colima profile, so your usual Docker setup is not touched
colima start qnx --vm-type vz --vz-rosetta --cpu 4 --memory 6 --disk 40
export DOCKER_CONTEXT=colima-qnx
```

Build a minimal image from [`files/Dockerfile`](files/Dockerfile) (Ubuntu 22.04 for `linux/amd64`, the
build tools, and your own user so that files keep your ownership):

```bash
docker build -t qnx800 --platform linux/amd64 \
  --build-arg USER_NAME="$(id -un)" --build-arg USER_ID="$(id -u)" --build-arg GROUP_ID="$(id -g)" files/
```

Create the container. Mount only what it needs: the SDP folder, your work folder, and two folders
that keep the QNX Software Center and its licence data on the Mac.

```bash
mkdir -p ~/qnx800 ~/qnxwork ~/qnxwork/dotqnx ~/qnxwork/qsc
docker create -it --name qnx-build --platform linux/amd64 --net=host \
  -v ~/qnx800:/home/$USER/qnx800 -v ~/qnxwork:/home/$USER/qnxwork \
  -v ~/qnxwork/dotqnx:/home/$USER/.qnx -v ~/qnxwork/qsc:/home/$USER/qnx \
  qnx800 /bin/bash
docker start qnx-build
docker exec -it qnx-build bash        # a shell in the build container
```

No `--privileged` flag and no home-directory mount: the container sees only these folders.

*You should see* a prompt like `you@colima-qnx:~$`, and `uname -m` prints `x86_64` (Rosetta at work).

![The Mac reports arm64, the build container reports x86_64 and Ubuntu 22.04](images/01-container.png)

## 3. Install QNX SDP 8.0 with the command-line Software Center

The container does not see your Downloads folder. On the Mac, copy the installer into the shared
folder: `cp ~/Downloads/qnx-setup-2.0.4-*-linux.run ~/qnxwork/`. Then, inside the container:

```bash
bash ~/qnxwork/qnx-setup-2.0.4-*-linux.run
```

**First, know this:** under Rosetta, the Java client and GCC sometimes crash at random with
`Segmentation fault`, even on `-help`. It is not your command: run it again. In scripts, wrap each
step in a retry loop: `for i in 1 2 3 4 5; do "$@" && break; done`.

It shows the QNX licence agreement: read it and accept it yourself. Install it into `~/qnx`
(mounted from the Mac, so it survives a new container). `--help` lists the options of the archive.

Then, with the command-line client (`qnxsoftwarecenter_clt`), activate your key and install the SDP.
`read -s` keeps the password out of the shell history (the process list can still show it while a
command runs, so do this on your own machine only):

```bash
C=~/qnx/qnxsoftwarecenter/qnxsoftwarecenter_clt
read -r -p "myQNX user: " U; read -r -s -p "myQNX password: " P; echo
$C -myqnx.user "$U" -myqnx.password "$P" -addLicenseKey XXXX-XXXX-XXXX-XXXX-XXXX
$C -myqnx.user "$U" -myqnx.password "$P" -mirrorBaseline qnx800
$C -myqnx.user "$U" -myqnx.password "$P" -installBaseline com.qnx.qnx800 -destination ~/qnx800
$C -myqnx.user "$U" -myqnx.password "$P" -installPackage com.qnx.qnx800.quickstart.qemu -destination ~/qnx800
unset P
```

Learned the hard way: **`-syncLicenseKeys` alone does not activate anything.** It reported success
and the downloads were still refused. The client's own `-help` lists `-addLicenseKey <key>`
("activate license key"); `-listLicenseKeys` shows what is recorded.

The Quick Start image arrives as split archives. Unpack it (plain `tar`, this works on the Mac too):

```bash
cd ~/qnx800/images/qemu && sh unpack_qemu_image.sh
```

*You should see* `~/qnx800` holding `qnxsdp-env.sh`, `host/` and `target/`, and
`~/qnx800/images/qemu/qemu/output/` holding `ifs.bin` and `disk-qemu.vmdk`.

## 4. Cross-compile a message-passing program with qcc

[`files/hello_msg.c`](files/hello_msg.c) is about 50 lines. One process, two threads: a server thread
owns a **channel** (`ChannelCreate`), the main thread **connects** to it (`ConnectAttach`) and
**sends** (`MsgSend`). The server **receives** (`MsgReceive`) and **replies** (`MsgReply`). The
sender stays blocked until the reply arrives: this send-receive-reply rendezvous is the heart of
QNX Neutrino, and every driver and resource manager is built on it.

```c
chid = ChannelCreate(0);                                     /* server side */
int coid = ConnectAttach(0, 0, chid, _NTO_SIDE_CHANNEL, 0);  /* client side */
MsgSend(coid, msg, strlen(msg) + 1, rep, sizeof rep);        /* blocks until MsgReply */
```

In the build container:

```bash
source ~/qnx800/qnxsdp-env.sh
qcc -V                                      # lists gcc_ntox86_64 and gcc_ntoaarch64le
cd ~/qnxwork && qcc -Vgcc_ntox86_64 -Wall -O2 -o hello_msg hello_msg.c
file hello_msg                              # ELF 64-bit ... interpreter /usr/lib/ldqnx-64.so.2
```

It takes under a second. `ldqnx-64.so.2` in the `file` output is the QNX dynamic linker: the binary
is for QNX, not for Linux. For a Raspberry Pi 5 use `-Vgcc_ntoaarch64le` instead.

![qcc -V lists the QNX targets; the program compiles in 0.7 s into a binary for the QNX dynamic linker](images/02-qcc.png)

You can now stop the build container to give its memory to QEMU: `docker stop qnx-build; colima stop qnx`.

## 5. Boot QNX 8.0 on the Mac with QEMU

Back on the Mac (not in the container), [`files/run-qemu.sh`](files/run-qemu.sh) boots the Quick
Start image with Homebrew's QEMU:

```bash
qemu-system-x86_64 -snapshot -cpu max -smp 4 -m 4G -accel tcg,thread=multi \
  -kernel ~/qnx800/images/qemu/qemu/output/ifs.bin \
  -drive file=$HOME/qnx800/images/qemu/qemu/output/disk-qemu.vmdk,if=ide \
  -netdev user,id=net0,hostfwd=tcp:127.0.0.1:2222-:22 -device virtio-net-pci,netdev=net0 \
  -device virtio-rng-pci -display none -vga none -serial mon:stdio
```

* There is no hardware acceleration for an x86_64 guest on Apple Silicon: QEMU translates every
  instruction (`tcg`). It is slower than real hardware, but it is a real QNX 8.0 kernel.
* The SDP also has `mkqnximage --run`, but it lives in the Linux tools: started from the container,
  QEMU would run under Rosetta inside a VM. Homebrew's native QEMU on the Mac avoids that layer.
* `-snapshot` keeps the disk image untouched: every boot starts clean. Anything you copy to the
  target, including SSH keys, is gone at the next boot.
* Port 2222 on the Mac is forwarded to the guest's SSH server.

The console shows the boot log in the terminal. On the M5 it took 25 to 30 seconds; the boot is
done when the log stops after a line like `Process count:27`. SSH answers a few seconds later (if
you get `Connection refused` or a reset right after boot, sshd is not up yet: try again). To quit
QEMU from that terminal, type `Ctrl-a` then `x`.

The errors about `/dev/screen` are expected: with `-display none` there is no graphics device, so
the image skips its graphical demo launcher. Everything this tutorial needs (the shell, SSH,
message passing) does not use it.

![End of the QNX 8.0 boot log in QEMU: the /dev/screen messages are harmless, the boot ends at Process count](images/03-boot.png)

## 6. Copy, run, become root

The Quick Start image has a demo user `qnxuser` with the password `qnxuser`; on this image,
`qnxuser` can `sudo` with no password. From another terminal on the Mac (both commands ask for the
password `qnxuser`):

```bash
scp -P 2222 ~/qnxwork/hello_msg qnxuser@127.0.0.1:/tmp/
ssh -p 2222 qnxuser@127.0.0.1 /tmp/hello_msg
```

With `-snapshot` the guest is fresh at every boot, and its SSH host key may change: if `ssh` warns
that the host identification changed, run `ssh-keygen -R '[127.0.0.1]:2222'` and connect again.

Expected output:

```
running on QNX 8.0.0 (x86pc)
reply: server (pid 4616218, tid 1) got: hello from an Apple Silicon Mac
reply: server (pid 4616218, tid 1) got: bye
```

Programs that create resource managers or change other processes' priorities need root:
`ssh -p 2222 qnxuser@127.0.0.1 'sudo -n id'` prints `uid=0(root)`. These demo credentials are for a
local, disposable target only.

![scp and ssh to the QNX target: the message-passing program prints its replies, sudo gives root](images/04-run.png)

## 7. Two processes: find a server by name

In step 4, client and server were two threads of one process, so the client could use the channel
ID directly. Real QNX systems are made of separate processes: a driver, a service, an application.
A client in another process needs a way to **find** the server. The simplest is the name service:

* the server calls **`name_attach()`**, which creates its channel and publishes a name under
  `/dev/name/local/`;
* the client calls **`name_open()`** with the same name and gets a connection to that channel;
* after that it is the same send-receive-reply as before, across process boundaries.

The three files are in [`files/two_proc/`](files/two_proc/):
[`msg_proto.h`](files/two_proc/msg_proto.h) (the message layout both sides share),
[`msg_server.c`](files/two_proc/msg_server.c) and [`msg_client.c`](files/two_proc/msg_client.c).

```c
/* server */
name_attach_t *att = name_attach(NULL, "tuto_hello", 0);
int rcvid = MsgReceive(att->chid, &msg, sizeof msg, &info);   /* info.pid = the client's pid */
MsgReply(rcvid, EOK, &rep, sizeof rep);

/* client, in another process */
int coid = name_open("tuto_hello", 0);
MsgSend(coid, &msg, sizeof msg, &rep, sizeof rep);
```

Three details the one-process example did not need:

* **Every message starts with a 16-bit type.** Types from `_IO_BASE` to `_IO_MAX` belong to the
  POSIX I/O protocol (open, read, write…). Our type is `_IO_MAX + 1`, outside that range.
* **`name_open()` itself sends a message**, of type `_IO_CONNECT`. The server must answer it with
  `MsgReply(rcvid, EOK, NULL, 0)` or the client's `name_open()` never returns.
* **A pulse arrives when a client goes away** (`_PULSE_CODE_DISCONNECT`). The server calls
  `ConnectDetach()` on it to free the connection. Pulses have `rcvid == 0` and need no reply.

In the build container, compile both programs (`cp` them to `~/qnxwork` first):

```bash
cd ~/qnxwork
qcc -Vgcc_ntox86_64 -Wall -Wextra -O2 -o msg_server msg_server.c
qcc -Vgcc_ntox86_64 -Wall -Wextra -O2 -o msg_client msg_client.c
```

Copy them to the target with `scp -P 2222 msg_server msg_client qnxuser@127.0.0.1:/tmp/`, open a
shell with `ssh -p 2222 qnxuser@127.0.0.1`, then on QNX:

```bash
cd /tmp
./msg_server &                       # the server, in the background
ls /dev/name/local                   # its name is published: tuto_hello
./msg_client 'hello from process B'  # a second process sends, blocks, gets the reply
./msg_client stop                    # a third one asks the server to stop
```

![Server and client as separate processes on QNX 8.0: the client finds the server by name, sends, and gets the reply](images/05-two-proc.png)

*You should see* three different pids: the server's, and one for each client run. No root is needed
for `name_attach()` in the local namespace. If the server is not running, the client prints
`name_open (is msg_server running?): No such file or directory`.

## 8. Going further: CMake and real projects

[`files/qnx-x86_64.cmake`](files/qnx-x86_64.cmake) is a CMake toolchain file for the same compiler:

```bash
source ~/qnx800/qnxsdp-env.sh
cmake -S . -B build-qnx -G Ninja -DCMAKE_TOOLCHAIN_FILE=qnx-x86_64.cmake && cmake --build build-qnx
```

Pitfalls we hit with it:

* **Testing for QNX in `CMakeLists.txt`.** With the CMake of Ubuntu 22.04 (3.22) the variable `QNX`
  is not set; `QNXNTO` is. Test `if(CMAKE_SYSTEM_NAME STREQUAL "QNX")`, which works everywhere.
* **Typed open control blocks (OCBs) in a resource manager.** In QNX 8.0, `RESMGR_OCB_T` stays
  `void` unless you define it before the headers. If your handlers use `ocb->attr`, put
  `#define IOFUNC_OCB_T struct _iofunc_ocb` and `#define RESMGR_OCB_T struct _iofunc_ocb`
  (with a forward declaration of the struct) above `#include <sys/iofunc.h>`.
* **Timing under emulation.** Under TCG the whole guest can stall for tens of milliseconds. Real-time
  code that watches its own deadlines will see false alarms in QEMU; measure on hardware, or make the
  threshold configurable for the emulator.

A complete project built exactly this way, with a resource manager, pulses, timers and three
real-time processes: [antiTOUT for QNX](https://github.com/LeDenti/antitout-qnx).

## Troubleshooting

| Symptom | Cause | Fix |
|---|---|---|
| `Segmentation fault` from `qnxsoftwarecenter_clt` or `qcc` | random crash of x86_64 code under Rosetta | run it again; retry loop in scripts |
| downloads refused after login | licence key not activated | `-addLicenseKey <key>`; `-syncLicenseKeys` alone is not enough |
| `images/qemu/qemu/output` missing | the Quick Start archives are not unpacked | `sh unpack_qemu_image.sh` in `~/qnx800/images/qemu` |
| `ssh` says the host identification changed | fresh guest after `-snapshot` | `ssh-keygen -R '[127.0.0.1]:2222'` |
| `/dev/screen check failed` during boot | no graphics device with `-display none` | harmless: the shell and SSH do not need it |
| client prints `name_open … No such file or directory` | the server is not running | start `./msg_server &` first |
| `Connection refused` on port 2222 | QEMU is listening, sshd in the guest is not up yet | wait a few seconds, retry |
| your SSH key or files disappeared | `-snapshot` | copy them again after each boot, or drop `-snapshot` on a copy of the image |
| deadline alarms in your real-time code under QEMU | full software emulation stalls the guest | test timing on hardware |

## What you learned

* QNX host tools run on an Apple Silicon Mac through an x86_64 Linux container under Rosetta, with
  no macOS Software Center needed.
* The QNX Software Center works without its GUI, from `qnxsoftwarecenter_clt`.
* `qcc -Vgcc_ntox86_64` (or `gcc_ntoaarch64le`) cross-compiles for QNX 8.0.
* The QNX 8.0 Quick Start image runs on the Mac in QEMU.
* Send-receive-reply is a few calls: `ChannelCreate`, `ConnectAttach`, `MsgSend`, `MsgReceive`,
  `MsgReply`.
* Between processes, `name_attach` and `name_open` let a client find a server by name; the server
  also answers `_IO_CONNECT` and cleans up on `_PULSE_CODE_DISCONNECT`.

*Written during the QNX Global Hackathon 2026 by matter-x- (GitHub: LeDenti), with an AI coding
assistant (Claude Code). Licence: MIT for the code in `files/`, CC BY 4.0 for this text.*
