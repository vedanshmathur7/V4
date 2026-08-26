# Mini Docker Architecture Specification & Execution Plan

## 1. System Architecture Overview
Mini Docker is a standalone, lightweight Linux container engine written in C++17. It isolates process execution from the host operating system by leveraging native Linux Kernel primitives including Control Groups v2 (cgroups v2), namespaces, and chroot filesystem switching.

```
+-------------------------------------------------------------------------------+
|                                  HOST SYSTEM                                  |
|                                                                               |
|   +-----------------------------------------------------------------------+   |
|   |                           mini_docker CLI                             |   |
|   +-----------------------------------------------------------------------+   |
|                                       |                                       |
|             1. Configures Cgroup v2 (/sys/fs/cgroup/.../mini_docker_<pid>)    |
|             2. Configures User & Group Mappings (UID 0 Mapping)               |
|             3. Invokes clone() with Namespace Isolation Flags               |
|                                       |                                       |
|                                       v                                       |
|   +-----------------------------------------------------------------------+   |
|   |                         CHILD PROCESS (PID 1)                         |   |
|   |                                                                       |   |
|   |   Namespaces Applied:                                                 |   |
|   |   - CLONE_NEWUTS  -> sethostname("container-hostname")                |   |
|   |   - CLONE_NEWNS   -> MS_PRIVATE propagation + chroot(rootfs)          |   |
|   |   - CLONE_NEWPID  -> Isolated /proc mount                             |   |
|   |   - CLONE_NEWIPC  -> Isolated IPC semaphores & shared memory          |   |
|   |   - CLONE_NEWUSER -> Privileged execution mapping                     |   |
|   |                                                                       |   |
|   |   Execution:                                                          |   |
|   |   - execvp(argv[0], argv) -> Overwrites image with target command     |   |
|   +-----------------------------------------------------------------------+   |
|                                       |                                       |
|             Parent waitpid() & Cgroup Resource Cleanup on Exit                |
+-------------------------------------------------------------------------------+
```

---

## 2. Kernel System Calls & Technical Primitives

| Primitive | Interface / System Call | Purpose |
| :--- | :--- | :--- |
| **Namespace Creation** | `clone(child_main, stack, CLONE_NEWUTS \| CLONE_NEWPID \| CLONE_NEWNS \| CLONE_NEWIPC \| CLONE_NEWUSER)` | Instantiates isolated kernel namespace boundaries |
| **Hostname Isolation** | `sethostname(name, len)` | Changes hostname within UTS namespace |
| **Mount Isolation** | `mount(NULL, "/", NULL, MS_REC \| MS_PRIVATE, NULL)` | Prevents container mounts from propagating to host |
| **Root Filesystem Switch** | `chroot(path)` & `chdir("/")` | Confines filesystem access to designated rootfs |
| **Process Table Visibility** | `mount("proc", "/proc", "proc", 0, NULL)` | Mounts container-private procfs for PID 1 process table |
| **User ID Mapping** | `/proc/<pid>/uid_map` & `gid_map` | Maps host user ID to root (UID 0) inside container |
| **Resource Control** | `/sys/fs/cgroup/.../memory.max` & `pids.max` | Restricts memory consumption and maximum process threads |

---

## 3. Implementation Modules

### Module 1: Root Filesystem Provisioning (`setup_rootfs.sh`)
- Constructs a minimal Linux root directory structure (`/bin`, `/dev`, `/etc`, `/proc`, `/sys`, `/tmp`).
- Installs `busybox` and generates relative applet symlinks for essential utilities (`sh`, `ls`, `ps`, `cat`, etc.).

### Module 2: Container Runtime Engine (`mini_docker.cpp`)
- **CLI Parser**: Parses runtime flags `--hostname`, `--memory`, `--pids`, `--rootfs`.
- **Cgroups v2 Controller**: Dynamically creates cgroup directories under system or delegated user slices, applies memory and pid caps, assigns child PID to `cgroup.procs`, and cleans up upon termination.
- **Synchronization Pipe**: Synchronizes parent UID/GID mapping with child namespace initialization before `execvp`.
- **User Interface**: Renders startup banner and colorized initialization logs.

---

## 4. Verification & Testing Suite

1. **Hostname Isolation Test**:
   ```bash
   ./mini_docker run --hostname container-v1 /bin/hostname
   ```
   *Expected Result*: Output displays `container-v1` while host hostname remains unchanged.

2. **Process Namespace Isolation Test**:
   ```bash
   ./mini_docker run /bin/ps
   ```
   *Expected Result*: Output shows only PID 1 (`/bin/ps`) inside the container process table.

3. **Filesystem Isolation Test**:
   ```bash
   ./mini_docker run /bin/ls -la /
   ```
   *Expected Result*: Output displays only the isolated BusyBox rootfs directory tree.

4. **Resource Limitation Test**:
   ```bash
   ./mini_docker run --memory 50 --pids 10 /bin/sh
   ```
   *Expected Result*: Host sets cgroup limits to 50MB memory and 10 PIDs.
