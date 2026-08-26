While the term historically refers to early multi-user operating systems, in modern Linux it specifically refers to the UTS Namespace, a kernel feature used to isolate two system identifiers: the hostname and the NIS (Network Information Service) domain name.

Chalo bilkul basics se samjhata hoon.

## Namespace hai kya, simple words mein

Socho tere Linux system mein normally **saari processes ek hi "duniya"** share karti hain:
- Sabko same hostname dikhta hai (`hostname` command se)
- Sabki PID numbering same list se aati hai (process 1 se lekar jitne bhi chal rahe hon)
- Sabko same filesystem (`/`) dikhta hai
- Sabka same network (same IP, same ports)

**Namespace ka matlab: ek process ke liye ek "chhota sa bubble" bana dena jisme use lagta hai ki wo apni alag, private duniya mein chal raha hai — jabki asal mein wo usi machine pe chal raha hai baaki sab ke saath.**

Docker container yehi to hai — ek normal Linux process hi hai, bas namespaces ke through usko illusion diya gaya hai ki wo apna alag system hai.

## Real-life analogy

Socho ek building hai (tera Linux system). Normally sab log same building address use karte hain, same hallway se corridor dikhta hai sabko.

Ab agar kisi ek office ko **partition** laga ke bol do "tere liye ye tera apna chhota sa building hai" — wo office wala insaan andar se lagta hai jaise wo alag building mein hai, par asal mein wahi building hai, bas uski **view restrict** kar di gayi hai.

Namespace = ye partition. Alag-alag cheezon ke liye alag partition:
- **UTS namespace** → hostname/domain name ka partition
- **PID namespace** → process ID list ka partition (andar wale ko lagta hai wo `PID 1` hai, jaise fresh system boot hua ho)
- **Mount namespace** → filesystem view ka partition (andar se sirf apna filesystem dikhega)
- **Network namespace** → network stack ka partition (apna IP, apne ports)

## Aaj ka checkpoint: sirf UTS namespace (hostname wala)

Sabse simple hai — isse start karte hain.

### Step 1: Concept — `unshare()` system call

`unshare()` ek system call hai jo current process ko bolta hai: "mujhe is cheez ke liye ek **naya, khaali partition** de do, jo bas mera hoga."

Hum flag denge `CLONE_NEWUTS` — matlab "mujhe naya UTS namespace do" (UTS = hostname/domain name wala namespace).

### Step 2: Code likh — `uts_namespace.cpp`

```cpp
#include <iostream>
#include <cstring>
#include <unistd.h>
#include <sched.h>       // unshare() aur CLONE_NEWUTS yahan se aate hain

int main() {
    // Naya UTS namespace bana do is process ke liye
    if (unshare(CLONE_NEWUTS) < 0) {
        perror("unshare failed");
        return 1;
    }

    // Ab hostname change karo — ye sirf IS process ke naye namespace mein hoga
    if (sethostname("my-container", 12) < 0) {
        perror("sethostname failed");
        return 1;
    }

    // Verify karo — apna hostname print karke dekho
    char hostname[256];
    gethostname(hostname, sizeof(hostname));
    std::cout << "Hostname inside process: " << hostname << std::endl;

    std::cout << "Press Enter to exit and check host system's hostname...\n";
    std::cin.get();

    return 0;
}
```

### Step 3: Compile

```bash
g++ -g -O0 -o uts_namespace uts_namespace.cpp
```

### Step 4: Run — **lekin root/sudo chahiye hoga**

```bash
sudo ./uts_namespace
```
Namespaces banana root privilege maangta hai (security reason — warna koi bhi random process apni "duniya" fake kar sakta).

### Step 5: Verify — dusre terminal mein

Jab tak `uts_namespace` process "Enter dabao" pe ruka hai, **ek dusra terminal khol** aur:
```bash
hostname
```
Ye tera **actual system ka hostname** dikhayega — change nahi hua hoga. Sirf us ek process ke andar hostname change hua tha, baaki poora system untouched hai.

Fir wapas `uts_namespace` wale terminal mein Enter dabaake process exit kar de.

## Kya samajhna hai isse

- `unshare()` current process ko naya "bubble" de deta hai — us bubble ke andar jo bhi change karo (hostname), bahar effect nahi hota
- Ye exact wahi trick hai jo Docker `docker run --hostname myapp` karte waqt use karta hai
- Root privilege kyun chahiye — kyunki namespace = isolation guarantee, aur isolation banane ka power restricted hona chahiye

Kar ke bata kya output aaya, aur agla step (PID namespace, thoda tricky hai `fork()` ke saath combine karna padta hai) chahiye to bol.