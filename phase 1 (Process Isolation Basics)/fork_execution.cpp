#include <iostream> 
// Matlab: C++ ki standard Input/Output stream library ko include karta hai.
// Kyun zaroori hai? std::cout aur std::endl use karke terminal pe output print karne ke liye.

#include <unistd.h>
//Isme system calls define hote hain jaise fork(), execve(), getpid(), aur getppid().

#include <sys/wait.h>
//waitpid() function define hota hai.
// Matlab: Process waiting aur status macros se related header file.
// Kyun zaroori hai? waitpid() function aur WEXITSTATUS() macro ka access lene ke liye.

// pid_t is a data type used in Unix-like operating systems to represent process identifiers.

// "/bin/ls": This tells the operating system the exact location of the file to execute.args: Passes your array of arguments to the program.nullptr (The Bug): This is the third parameter, meant for environment variables. Passing nullptr directly here is illegal in execve on Linux/Unix.

int main() {
    std::cout << "Parent PID: " << getpid() << std::endl;

    pid_t pid = fork();

    if (pid < 0) {
        perror("fork failed");
        return 1;
    }
    else if (pid == 0) {
        // Ye block sirf CHILD process mein chalega
        //kyunki Child me pid ki value 0 mili hai.
        std::cout << "Child PID: " << getpid() << " (parent PID: " << getppid() << ")\n";

        // Array of strings containing the command and its arguments.

            char* args[] = {(char*)"ls", (char*)"-l", nullptr};
            execve("/bin/ls", args, nullptr);
            

        // Yahan tak agar pahunche to matlab execve fail ho gaya
        perror("execve failed");
        return 1;
    }
    else {
        // Ye block sirf PARENT process mein chalega
        std::cout << "Parent waiting for child (PID: " << pid << ")\n";
        int status;
        waitpid(pid, &status, 0);
        std::cout << "Child finished, exit status: " << WEXITSTATUS(status) << std::endl;
    }

    return 0;
}