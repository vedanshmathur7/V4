#include <iostream>
#include <string>
#include <vector>
#include <fstream>
#include <filesystem>
#include <cstring>
#include <cstdlib>
#include <thread>
#include <chrono>
#include <unistd.h>
#include <sched.h>
#include <sys/wait.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/types.h>

struct ContainerConfig {
    std::string hostname = "mini-container";
    std::string rootfs = "./rootfs";
    long memory_mb = 100;
    int max_pids = 50;
    std::vector<std::string> cmd;
};

// Print Sexy ASCII Art Banner
void print_banner() {
    std::cout << "\033[1;36m"; // Cyan color
    std::cout << R"(
    ___________   _____    __    _________   _____   ________ 
   / ____/  _/ | / /   |  / /   /  _/__  /  /  _/ | / / ____/ 
  / /_   / //  |/ / /| | / /    / /   / /   / //  |/ / / __   
 / __/ _/ // /|  / ___ |/ /____/ /   / /___/ // /|  / /_/ /   
/_/   /___/_/ |_/_/  |_/_____/___/  /____/___/_/ |_/\____/    
                                                              
 _    ______  ________  _____                                 
| |  / / __ \/  _/ __ \/ ___/                                 
| | / / / / // // / / / /__ \                                 
| |/ / /_/ // // /_/ /___/ /                                  
|___/\____/___/_____//____/                                   
)" << "\033[0m\n";

    std::cout << "\033[1;33m[Mini Docker Runtime]\033[0m Initializing process isolation";
    for (int i = 0; i < 3; i++) {
        std::cout << "." << std::flush;
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    }
    std::cout << "\n" << std::endl;
}

// Auto-detect user cgroup v2 path from /proc/self/cgroup
std::string get_user_cgroup_base() {
    std::ifstream cgroup_file("/proc/self/cgroup");
    if (!cgroup_file.is_open()) {
        return "/sys/fs/cgroup";
    }
    std::string line;
    while (std::getline(cgroup_file, line)) {
        size_t last_colon = line.find_last_of(':');
        if (last_colon != std::string::npos) {
            std::string rel_path = line.substr(last_colon + 1);
            if (!rel_path.empty() && rel_path != "/") {
                return "/sys/fs/cgroup" + rel_path;
            }
        }
    }
    return "/sys/fs/cgroup";
}

// Cgroups v2 Setup & Cleanup
std::string setup_cgroups(pid_t child_pid, const ContainerConfig& config) {
    std::string base_dir = "/sys/fs/cgroup";
    std::string cgroup_dir = base_dir + "/mini_docker_" + std::to_string(child_pid);

    std::error_code ec;
    std::filesystem::create_directory(cgroup_dir, ec);

    if (ec) {
        base_dir = get_user_cgroup_base();
        cgroup_dir = base_dir + "/mini_docker_" + std::to_string(child_pid);
        ec.clear();
        std::filesystem::create_directory(cgroup_dir, ec);
        if (ec) {
            std::cerr << "\033[33m[MiniDocker Host Info] Cgroup directory creation restricted: " << ec.message() << "\033[0m\n";
            return "";
        }
    }

    try {
        if (config.memory_mb > 0) {
            std::ofstream mem_file(cgroup_dir + "/memory.max");
            if (mem_file.is_open()) {
                mem_file << (config.memory_mb * 1024 * 1024);
                mem_file.close();
                std::cout << "\033[32m[MiniDocker Host] Applied Memory limit: " << config.memory_mb << " MB\033[0m\n";
            }
        }

        if (config.max_pids > 0) {
            std::ofstream pids_file(cgroup_dir + "/pids.max");
            if (pids_file.is_open()) {
                pids_file << config.max_pids;
                pids_file.close();
                std::cout << "\033[32m[MiniDocker Host] Applied PIDs limit: " << config.max_pids << " processes\033[0m\n";
            }
        }

        std::ofstream procs_file(cgroup_dir + "/cgroup.procs");
        if (procs_file.is_open()) {
            procs_file << child_pid;
            procs_file.close();
            std::cout << "\033[32m[MiniDocker Host] Child PID " << child_pid << " assigned to Cgroup: " << cgroup_dir << "\033[0m\n";
        }
    } catch (const std::exception& e) {
        std::cerr << "[MiniDocker Host Info] Cgroup limit setup: " << e.what() << std::endl;
    }
    return cgroup_dir;
}

void cleanup_cgroups(const std::string& cgroup_dir) {
    if (!cgroup_dir.empty() && std::filesystem::exists(cgroup_dir)) {
        std::error_code ec;
        std::filesystem::remove(cgroup_dir, ec);
        if (!ec) {
            std::cout << "\033[32m[MiniDocker Host] Cleaned up Cgroup directory: " << cgroup_dir << "\033[0m\n";
        }
    }
}

// User Namespace UID/GID Mapper
void setup_user_mappings(pid_t child_pid, uid_t uid, gid_t gid) {
    std::string uid_map_path = "/proc/" + std::to_string(child_pid) + "/uid_map";
    std::ofstream uid_map(uid_map_path);
    if (uid_map.is_open()) {
        uid_map << "0 " << uid << " 1";
        uid_map.close();
    }

    std::string setgroups_path = "/proc/" + std::to_string(child_pid) + "/setgroups";
    std::ofstream setgroups(setgroups_path);
    if (setgroups.is_open()) {
        setgroups << "deny";
        setgroups.close();
    }

    std::string gid_map_path = "/proc/" + std::to_string(child_pid) + "/gid_map";
    std::ofstream gid_map(gid_map_path);
    if (gid_map.is_open()) {
        gid_map << "0 " << gid << " 1";
        gid_map.close();
    }
}

struct ChildArgs {
    ContainerConfig config;
    int sync_pipe[2];
};

// Child Process Routine executed inside new namespaces
int child_main(void* arg) {
    ChildArgs* args = static_cast<ChildArgs*>(arg);
    const auto& config = args->config;

    close(args->sync_pipe[1]);
    char ch;
    (void)read(args->sync_pipe[0], &ch, 1);
    close(args->sync_pipe[0]);

    std::cout << "\033[1;34m========================================================\033[0m" << std::endl;
    std::cout << "\033[1;32m[MiniDocker Child] Starting container inside isolated namespaces...\033[0m" << std::endl;
    std::cout << "[MiniDocker Child] Process ID inside PID namespace: " << getpid() << std::endl;
    std::cout << "[MiniDocker Child] Effective UID inside container: " << getuid() << std::endl;

    // 1. UTS Namespace Isolation (Hostname)
    if (sethostname(config.hostname.c_str(), config.hostname.size()) < 0) {
        perror("[MiniDocker Child Error] sethostname failed");
        return 1;
    }
    std::cout << "[MiniDocker Child] Hostname set to: '\033[1;36m" << config.hostname << "\033[0m'" << std::endl;

    // 2. Mount Namespace Isolation (Private Propagation)
    if (mount(NULL, "/", NULL, MS_REC | MS_PRIVATE, NULL) < 0) {
        perror("[MiniDocker Child Warning] Private mount propagation warning");
    }

    // 3. Chroot RootFS Isolation
    std::string abs_rootfs = std::filesystem::absolute(config.rootfs).string();
    if (!std::filesystem::exists(abs_rootfs)) {
        std::cerr << "[MiniDocker Child Error] RootFS path does not exist: " << abs_rootfs << std::endl;
        return 1;
    }

    std::cout << "[MiniDocker Child] Changing root filesystem to: " << abs_rootfs << std::endl;
    if (chdir(abs_rootfs.c_str()) < 0 || chroot(abs_rootfs.c_str()) < 0 || chdir("/") < 0) {
        perror("[MiniDocker Child Error] chroot failed");
        return 1;
    }

    // 4. Mount ProcFS for PID isolation inside container
    mkdir("/proc", 0755);
    if (mount("proc", "/proc", "proc", 0, NULL) < 0) {
        perror("[MiniDocker Child Warning] procfs mount skipped/failed");
    } else {
        std::cout << "[MiniDocker Child] Isolated ProcFS mounted at /proc" << std::endl;
    }

    // Mount SysFS if available
    mkdir("/sys", 0755);
    mount("sysfs", "/sys", "sysfs", 0, NULL);

    std::cout << "[MiniDocker Child] Container initialized! Executing command: \033[1;33m";
    for (const auto& c : config.cmd) std::cout << c << " ";
    std::cout << "\033[0m\n\033[1;34m========================================================\033[0m\n" << std::endl;

    std::vector<char*> exec_args;
    for (const auto& s : config.cmd) {
        exec_args.push_back(const_cast<char*>(s.c_str()));
    }
    exec_args.push_back(nullptr);

    execvp(exec_args[0], exec_args.data());

    perror("[MiniDocker Child Error] execvp failed");
    return 1;
}

void print_usage(const char* prog) {
    std::cout << "Usage: " << prog << " run [OPTIONS] COMMAND [ARGS...]\n\n"
              << "Options:\n"
              << "  --hostname <name>   Set container hostname (default: mini-container)\n"
              << "  --memory <MB>       Set memory limit in MB (default: 100)\n"
              << "  --pids <count>      Set max process limit (default: 50)\n"
              << "  --rootfs <path>     Path to root filesystem (default: ./rootfs)\n"
              << "  --help              Display this help menu\n"
              << std::endl;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }

    std::string action = argv[1];
    if (action != "run") {
        print_usage(argv[0]);
        return 1;
    }

    ContainerConfig config;
    int i = 2;
    while (i < argc) {
        std::string arg = argv[i];
        if (arg == "--hostname" && i + 1 < argc) {
            config.hostname = argv[++i];
        } else if (arg == "--memory" && i + 1 < argc) {
            config.memory_mb = std::stol(argv[++i]);
        } else if (arg == "--pids" && i + 1 < argc) {
            config.max_pids = std::stoi(argv[++i]);
        } else if (arg == "--rootfs" && i + 1 < argc) {
            config.rootfs = argv[++i];
        } else if (arg == "--help") {
            print_usage(argv[0]);
            return 0;
        } else if (arg[0] != '-') {
            while (i < argc) {
                config.cmd.push_back(argv[i++]);
            }
            break;
        } else {
            std::cerr << "Unknown option: " << arg << std::endl;
            print_usage(argv[0]);
            return 1;
        }
        i++;
    }

    if (config.cmd.empty()) {
        config.cmd = {"/bin/sh"};
    }

    if (!std::filesystem::exists(config.rootfs)) {
        std::string exe_dir = std::filesystem::canonical("/proc/self/exe").parent_path().string();
        if (std::filesystem::exists(exe_dir + "/rootfs")) {
            config.rootfs = exe_dir + "/rootfs";
        }
    }

    // Print ASCII Art Banner & Loading Effect
    print_banner();

    std::cout << "\033[1;34m[MiniDocker Host]\033[0m Hostname: " << config.hostname << std::endl;
    std::cout << "\033[1;34m[MiniDocker Host]\033[0m Memory Limit: " << config.memory_mb << " MB" << std::endl;
    std::cout << "\033[1;34m[MiniDocker Host]\033[0m PIDs Limit: " << config.max_pids << std::endl;
    std::cout << "\033[1;34m[MiniDocker Host]\033[0m RootFS: " << config.rootfs << std::endl;

    int sync_pipe[2];
    if (pipe(sync_pipe) < 0) {
        perror("[MiniDocker Host Error] pipe creation failed");
        return 1;
    }

    const size_t STACK_SIZE = 1024 * 1024;
    char* stack = static_cast<char*>(malloc(STACK_SIZE));
    if (!stack) {
        perror("[MiniDocker Host Error] Failed to allocate stack");
        return 1;
    }
    char* stack_top = stack + STACK_SIZE;

    ChildArgs child_args{config, {sync_pipe[0], sync_pipe[1]}};

    uid_t host_uid = getuid();
    gid_t host_gid = getgid();

    int clone_flags = CLONE_NEWUSER | CLONE_NEWUTS | CLONE_NEWPID | CLONE_NEWNS | CLONE_NEWIPC | SIGCHLD;

    pid_t child_pid = clone(child_main, stack_top, clone_flags, &child_args);
    if (child_pid < 0) {
        perror("[MiniDocker Host Error] clone system call failed");
        free(stack);
        return 1;
    }

    close(sync_pipe[0]);

    setup_user_mappings(child_pid, host_uid, host_gid);
    std::string cgroup_dir = setup_cgroups(child_pid, config);

    (void)write(sync_pipe[1], "1", 1);
    close(sync_pipe[1]);

    int status;
    waitpid(child_pid, &status, 0);

    std::cout << "\033[1;34m[MiniDocker Host]\033[0m Container process (PID " << child_pid << ") exited with code: "
              << WEXITSTATUS(status) << std::endl;

    cleanup_cgroups(cgroup_dir);
    free(stack);

    return 0;
}
