Ye `man 7 namespaces` ka table hai — har row ek namespace type hai jo kernel level pe kuch specific isolate karta hai. Real examples:

**Cgroup (`CLONE_NEWCGROUP`)**
Process ko uska cgroup root `/` dikhta hai, jabki real cgroup tree kahin gehre nested hai. Real example: Docker container ke andar `cat /proc/self/cgroup` karo to `/` dikhega, host pe wahi container ka cgroup path `/sys/fs/cgroup/docker/<container-id>/` hoga.

**IPC (`CLONE_NEWIPC`)**
System V IPC objects (shared memory segments, semaphores, message queues) isolate karta hai. Real example: `ipcs -m` (shared memory list) do alag IPC namespaces mein alag output dega — ek container ka shared memory segment dusre container ko dikhega hi nahi, chahe wahi kernel ho.

**Network (`CLONE_NEWNET`)**
Apna network stack — interfaces, IP addresses, routing table, port numbers sab alag. Real example: container ke andar `ip addr` chalao to sirf `lo` (loopback) aur `eth0` (veth pair se) dikhega apne IP ke saath, jabki host ke `ip addr` mein poora alag set of interfaces hai. Isi wajah se do containers dono `port 8080` pe apne-apne server bina conflict ke chala sakte hain.

**Mount (`CLONE_NEWNS`)**
Apna filesystem mount table. Real example: `mount --bind /some/dir /mnt` container ke andar karo to host ka `/mnt` unaffected rahega — Docker isi se `docker run -v` volumes aur root filesystem isolation deta hai (`chroot`/`pivot_root` ke saath combine hota hai).

**PID (`CLONE_NEWPID`)**
Process apne namespace ke andar `PID 1` dikhta hai. Real example: container ke andar `ps aux` chalao to `bash`/`main process` PID `1` dikhega, jabki host ke `ps aux` mein wahi process PID `48213` jaisa kuch dikhega. Isse container "fresh boot hua system" jaisa lagta hai.

**Time (`CLONE_NEWTIME`)**
Boot time aur monotonic clock offset isolate karta hai. Real example: container ke andar `uptime` alag value dikha sakta hai host se — kaam aata hai container migration/checkpoint-restore (CRIU) mein jahan container ko lagna chahiye ki uska "uptime" continuous raha, chahe underlying host reboot hua ho.

**User (`CLONE_NEWUSER`)**
UID/GID mapping alag karta hai. Real example: container ke andar tu `root` (UID 0) ho sakta hai, lekin host pe wahi process actual UID `1000` (tera normal user) se map hota hai. Isi wajah se rootless Docker/Podman possible hai — container "root" hai par host pe unprivileged.

**UTS (`CLONE_NEWUTS`)**
Hostname aur NIS domain name isolate karta hai — jo tune abhi try kiya. Real example: `docker run --hostname web1` se container ke andar `hostname` command `web1` dikhata hai, host ka apna hostname untouched rehta hai.

**Practical note:** Docker container banane ke liye typically **6 namespaces** ek saath use hote hain (Mount, UTS, IPC, PID, Network, User) — Cgroup aur Time zyada advanced/optional use-cases ke liye hain. Tera roadmap ka Stage 2 isi core 4 (PID, UTS, Mount, Network) pe focus kar raha hai, jo sahi order hai.