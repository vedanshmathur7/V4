# Mini Docker (C++ Container Runtime from Scratch) - Final Architectural & Implementation Plan

## 1. Executive Summary & Overview
`Mini Docker` is a lightweight, low-level Linux container engine implemented in pure C++. It demonstrates containerization fundamentals from first principles by leveraging modern Linux kernel features without external dependencies like Docker or runc.

Key capabilities:
- **Namespace Isolation**: UTS (hostname), PID (process numbering), Mount (filesystem view), IPC (inter-process communication), and Network.
- **Filesystem Isolation**: Chroot/pivot_root and isolated `/proc` & `/sys` mounts using a minimal BusyBox root filesystem.
- **Resource Limits (Cgroups v2)**: Memory capping (`memory.max`) and process limits (`pids.max`) to protect the host against resource exhaustion and fork-bombs.
- **CLI Management**: Intuitive command-line interface supporting custom flags (`--memory`, `--pids`, `--hostname`, `--rootfs`).

---

## 2. Technical Architecture & Component Design

```
+-----------------------------------------------------------------------+
|                            HOST SYSTEM                                |
|                                                                       |
|   +---------------------------------------------------------------+   |
|   |                      mini_docker CLI                          |   |
|   +---------------------------------------------------------------+   |
|                                  |                                    |
|              1. Creates Cgroup v2 (/sys/fs/cgroup/mini_docker_<pid>)  |
|              2. Invokes clone() with Namespace Flags                  |
|                                  |                                    |
|                                  v                                    |
|   +---------------------------------------------------------------+   |
|   |                      CHILD PROCESS (PID 1)                    |   |
|   |                                                               |   |
|   |  Isolation Layers:                                            |   |
|   |  - CLONE_NEWUTS  -> sethostname("container-name")            |   |
|   |  - CLONE_NEWNS   -> MS_PRIVATE propagation + chroot(rootfs)  |   |
|   |  - CLONE_NEWPID  -> mount private /proc                       |   |
|   |  - CLONE_NEWIPC  -> Isolated IPC semaphores/shm             |   |
|   |  - CLONE_NEWNET  -> Isolated network stack                   |   |
|   |                                                               |   |
|   |  Execution:                                                   |   |
|   |  - execvp(cmd, args) -> Replaces PID 1 with /bin/sh or binary |   |
|   +---------------------------------------------------------------+   |
|                                  |                                    |
|              Parent waitpid() & Cgroup Cleanup on exit               |
+-----------------------------------------------------------------------+
```

---

## 3. Core System Calls & Kernel Interfaces Used

| Feature | System Call / Kernel Interface | Purpose |
| :--- | :--- | :--- |
| **Process Creation & Isolation** | `clone(child_fn, stack, CLONE_NEWUTS \| CLONE_NEWPID \| CLONE_NEWNS \| CLONE_NEWIPC \| SIGCHLD)` | Spawns container child process with new isolated namespaces |
| **Hostname Isolation** | `sethostname("container-name", len)` | Changes hostname inside UTS namespace without affecting host |
| **Mount Isolation** | `mount(NULL, "/", NULL, MS_REC \| MS_PRIVATE, NULL)` | Prevents container mounts/umounts from leaking to host |
| **Root Filesystem Switch** | `chroot(rootfs)` & `chdir("/")` | Restricts container process filesystem view to the rootfs directory |
| **Process Visibility** | `mount("proc", "/proc", "proc", 0, NULL)` | Mounts dedicated procfs so `ps` and `top` only show container processes |
| **Resource Control** | `/sys/fs/cgroup/mini_docker_<pid>/` (`memory.max`, `pids.max`, `cgroup.procs`) | Enforces resource limits via Linux Cgroups v2 |
| **Process Execution** | `execvp(argv[0], argv)` | Overwrites child process image with target container command |

---

## 4. Phase-by-Phase Implementation Strategy

### Phase 1: Environment & RootFS Preparation
- Download/populate a minimal BusyBox Linux rootfs in `./rootfs` containing standard binaries (`/bin/sh`, `/bin/ls`, `/bin/ps`, `/bin/mkdir`, `/bin/cat`, etc.).
- Prepare essential directories inside rootfs: `/proc`, `/sys`, `/dev`, `/tmp`.

### Phase 2: C++ CLI & Cgroups v2 Integration
- Build CLI argument parser in `mini_docker.cpp` handling flags:
  - `--hostname <name>` (Default: `mini-container`)
  - `--memory <MB>` (Default: 100MB)
  - `--pids <max_count>` (Default: 50)
  - `--rootfs <path>` (Default: `./rootfs`)
- Write Cgroups v2 controller module:
  - Create `/sys/fs/cgroup/mini_docker_<pid>/`.
  - Set `memory.max` in bytes.
  - Set `pids.max`.
  - Attach child PID to `cgroup.procs`.
  - Clean up cgroup directory when container finishes.

### Phase 3: Container Child Setup & Namespace Switching
- Allocate stack memory (`1MB`) using `malloc`/`mmap` with `MAP_STACK`.
- Invoke `clone()` with isolated namespace flags.
- In child process (`child_fn`):
  1. Set hostname (`sethostname`).
  2. Set mount propagation to `MS_PRIVATE`.
  3. `chroot()` to `rootfs` and `chdir("/")`.
  4. Mount `/proc` so PID 1 has fresh process statistics.
  5. Execute target command with `execvp`.

### Phase 4: Verification & Screenshots Plan
Run test scenarios to demonstrate isolation and limits:
1. **Hostname Isolation Test**: Verify `hostname` inside container vs host.
2. **PID Isolation Test**: Verify `ps aux` inside container shows PID 1 for `/bin/sh`.
3. **Cgroup Memory Test**: Verify memory limit by allocating memory exceeding quota.
4. **Cgroup Fork-Bomb Protection**: Test process limit using a controlled loop.

---

## 5. Verification Commands & Screenshot Guidelines for User

After compilation (`g++ -O2 -std=c++17 mini_docker.cpp -o mini_docker`), run the following with `sudo ./mini_docker`:

1. **Basic Interactive Shell**:
   ```bash
   sudo ./mini_docker run --hostname container-v1 /bin/sh
   # Inside container:
   hostname   # Output: container-v1
   ps aux     # Output: PID 1 /bin/sh
   exit
   ```

2. **Memory Limited Container**:
   ```bash
   sudo ./mini_docker run --memory 20 /bin/sh
   ```

3. **PIDs Limited Container**:
   ```bash
   sudo ./mini_docker run --pids 10 /bin/sh
   ```
