#include <iostream>
#include <cstring>
#include <unistd.h>
#include <sched.h>

int main() {
    // Pehle user namespace + UTS namespace dono ek saath maango
    if (unshare(CLONE_NEWUSER | CLONE_NEWUTS) < 0) {
        perror("unshare failed");
        return 1;
    }

    if (sethostname("my-container", 12) < 0) {
        perror("sethostname failed");
        return 1;
    }

    char hostname[256];
    gethostname(hostname, sizeof(hostname));
    std::cout << "Hostname inside process: " << hostname << std::endl;

    std::cout << "Press Enter to exit...\n";
    std::cin.get();

    return 0;
}