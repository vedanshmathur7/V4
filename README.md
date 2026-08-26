# Mini Docker: Low-Level C++ Container Engine

A lightweight, low-level Linux container engine implemented in pure C++. Mini Docker constructs isolated container environments from first principles using modern Linux kernel features, avoiding external container runtime dependencies such as Docker or runc.

## Technical Architecture & Features

### 1. Linux Namespace Isolation
- **UTS Namespace (`CLONE_NEWUTS`)**: Isolates hostname and domain name configuration.
- **PID Namespace (`CLONE_NEWPID`)**: Isolates process numbering, ensuring the entrypoint container process starts as PID 1 and hides host processes.
- **Mount Namespace (`CLONE_NEWNS`)**: Establishes private mount propagation (`MS_PRIVATE`) for isolated mount points.
- **IPC Namespace (`CLONE_NEWIPC`)**: Isolates System V IPC objects and POSIX message queues.
- **User Namespace (`CLONE_NEWUSER`)**: Maps container root (`UID 0`) to the executing host user, enabling secure unprivileged execution.

### 2. Filesystem Isolation
- Restricts process filesystem access to a dedicated BusyBox root filesystem (`rootfs`) using `chroot` and `chdir`.
- Mounts a dedicated, isolated `/proc` filesystem inside the container to restrict process visibility exclusively to the container PID namespace.

### 3. Resource Management via Cgroups v2
- Configures Linux Control Groups v2 (`cgroup2`) under `/sys/fs/cgroup`.
- Sets memory caps (`memory.max`) to prevent memory exhaustion.
- Enforces process count limits (`pids.max`) to mitigate fork-bomb vulnerabilities.
- Performs automated cgroup lifecycle cleanup upon process termination.

---

## Directory Structure

```
.
├── phase 1 (Process Isolation Basics)/         # Process creation primitives (fork, execve)
├── phase 2 (Namespaces - core of containers)/ # Early namespace prototypes
├── project - mini docker/
│   ├── mini_docker.cpp                         # Core C++ container runtime engine
│   ├── setup_rootfs.sh                         # Script to generate minimal BusyBox rootfs
│   ├── final_plan.md                           # Architectural documentation
│   └── plan.md                                 # Development roadmap
├── .gitignore
└── README.md
```

---

## Prerequisites

- Operating System: Linux (Kernel 5.x or higher with Cgroups v2 enabled)
- Compiler: GCC/G++ with C++17 support
- Utilities: `busybox` (installed on system path)

---

## Installation & Setup

1. Clone the repository:
   ```bash
   git clone https://github.com/vedanshmathur7/V4.git
   cd "V4/project - mini docker"
   ```

2. Generate the minimal root filesystem:
   ```bash
   chmod +x setup_rootfs.sh
   ./setup_rootfs.sh
   ```

3. Compile the Mini Docker engine:
   ```bash
   g++ -O2 -std=c++17 -o mini_docker mini_docker.cpp
   ```

---

## Usage

### Display Help & CLI Options
```bash
./mini_docker --help
```

### Run Interactive Container Shell
```bash
./mini_docker run --hostname container-v1 --memory 100 --pids 20 /bin/sh
```

### Run Commands inside Container
```bash
./mini_docker run --hostname test-box /bin/hostname
./mini_docker run /bin/ps
./mini_docker run /bin/ls -la /
```

---

## Verification & Isolation Testing

1. **Hostname Isolation**: Verify `hostname` output matches specified `--hostname` flag without affecting host system hostname.
2. **Process Visibility**: Verify `ps` command inside container reports entrypoint process as PID 1.
3. **Filesystem Isolation**: Verify `ls /` displays only BusyBox rootfs structure.

---

## License

MIT License
