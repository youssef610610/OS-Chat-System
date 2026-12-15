<div align="center">

# 💬 OS Chat System

**A Dual-Mode Linux Chat Application built in C++17 combining Local POSIX IPC, Multi-Client TCP Socket Networking, and a Unified Qt6/Qt5 Desktop GUI.**

![C++17](https://img.shields.io/badge/C%2B%2B-17-6C4CF1?style=for-the-badge&logo=cplusplus&logoColor=white)
![Linux POSIX](https://img.shields.io/badge/Platform-Linux%20POSIX-231E4D?style=for-the-badge&logo=linux&logoColor=white)
![Qt6 / Qt5](https://img.shields.io/badge/GUI-Qt6%20%2F%20Qt5%20Widgets-FF7A59?style=for-the-badge&logo=qt&logoColor=white)
![CMake](https://img.shields.io/badge/Build-CMake%203.16%2B-3D7BFF?style=for-the-badge&logo=cmake&logoColor=white)

*Operating Systems Course Project — Egyptian E-Learning University (EELU), Faculty of Computers & Information Technology (Year 3, Semester 1)*

</div>

---

## 📌 Overview

**OS Chat System** bridges core Operating Systems concepts with a real-time desktop chat experience on Linux. From a single unified Qt launcher, users can choose between two independent communication backends written from scratch using low-level POSIX APIs:

1. **Local Chat (POSIX IPC):** Zero-network inter-process communication on the same machine using POSIX Shared Memory (`/dev/shm`), circular ring buffers, and Named POSIX Semaphores.
2. **Network Chat (TCP Sockets):** Multi-client concurrent chat over localhost or LAN powered by a multi-threaded POSIX TCP server (`TcpServer`) and dual-thread TCP client (`TcpClient`), with optional 1-click embedded server hosting directly from the GUI.

---

## ✨ Key Features

### 🟠 Local Chat — POSIX IPC (`LocalChat/`)
- **Direct Shared Memory Mapping:** Uses `shm_open`, `ftruncate`, and `mmap(MAP_SHARED)` on `/os_chat_shm`.
- **Full-Duplex Dual Ring Buffers:** Separate 32-slot `q_0_to_1` and `q_1_to_0` circular buffers eliminate contention between send and receive directions.
- **Deadlock-Free Producer–Consumer Sync:** Three named POSIX semaphores per queue (`_empty`, `_full`, `_mutex`) plus `/os_chat_init_sem` for atomic slot claiming (max 2 users).
- **Hang-Free Shutdown & Automatic Cleanup:** Uses `sem_timedwait` (200 ms) so receiver threads exit cleanly; the last user to disconnect automatically unlinks shared memory and all 7 semaphores.
- **Live Peer Presence:** Lightweight `/os_chat_names` shared memory segment displays the peer's live online status and username in the GUI header.

### 🔵 Network Chat — Multi-Client TCP (`NetworkChat/`)
- **Concurrent Multi-Threaded Server (`TcpServer`):** Spawns a dedicated `std::thread` per connected client with mutex-protected client registry (`clientsMutex`) and thread-safe logging (`logMutex`).
- **Systems-Level Hardening:** `SO_REUSEADDR`, `SO_KEEPALIVE`, `SO_SNDTIMEO` (5 s), `MSG_NOSIGNAL` (prevents `SIGPIPE` crashes), `EINTR`-safe loops, and partial-send protection (`sendAll`).
- **Leak-Free Worker Management:** Reaps completed worker threads via `shared_ptr<atomic<bool>>` flags (preventing 8 MB stack leaks) and cleanly joins all active threads on `SIGINT`/`SIGTERM`.
- **Dual-Thread Client (`TcpClient`):** Separate caller thread and background `recvThread` with line-delimited (`\n`) stream framing and clean disconnect/reconnect support.
- **Built-in Commands:** `/name <new>`, `/users`, `/quit`, and real-time join/leave/rename broadcasts.

### 🟣 Unified Desktop GUI (`GUI/`)
- **Cohesive Design System (`CommonUI.h`):** Shared modern palette (`#231E4D`, `#6C4CF1`, `#3D7BFF`, `#FF7A59`, `#EEF0FA`), custom-painted `Bubble`, `Wallpaper`, `SendButton`, `SystemNotice`, and HiDPI avatars.
- **Home Launcher (`Home.cpp`):** Clean mode selector with seamless Back-to-Home navigation and fullscreen (`F11`) support across all views.
- **1-Click Embedded Server Hosting:** Switch between **Join Server** and **Host Server** tabs in the Network dialog; hosting starts `TcpServer` in a background thread and auto-detects your machine's LAN IP via `getifaddrs()`.
- **Collapsible Online Users Sidebar:** Displays room endpoint, live online users with `(You)` badge, in-chat username editing, and a Disconnect/Reconnect recovery banner.
- **Bilingual Arabic RTL & English LTR:** Automatic per-bubble text direction and alignment via `QTextOption`, plus thread-safe UI marshaling (`QMetaObject::invokeMethod` with `Qt::QueuedConnection`).

---

## 🏗️ System Architecture

```mermaid
flowchart TB
    subgraph GUI["Presentation Layer — Qt6 / Qt5 Widgets (GUI/)"]
        Home["Home Launcher<br/>Home.cpp"]
        LocalUI["Local Chat UI<br/>local/Local.cpp"]
        NetUI["Network Chat UI<br/>network/Network.cpp"]
        Common["Shared Theme & Widgets<br/>CommonUI.h"]
        Home --> LocalUI
        Home --> NetUI
        Common -.-> Home
        Common -.-> LocalUI
        Common -.-> NetUI
    end

    subgraph IPC["Local IPC Engine (LocalChat/)"]
        CM["ChatManager"]
        MQ["MessageQueue<br/>2 × RingBuffer (32 slots)"]
        SHM["SharedMemoryManager<br/>/os_chat_shm"]
        SEM["SemaphoreManager<br/>empty / full / mutex / init"]
        CM --> MQ
        CM --> SHM
        MQ --> SEM
    end

    subgraph NET["Network TCP Engine (NetworkChat/)"]
        TC["TcpClient<br/>Send + recvThread"]
        TS["TcpServer<br/>Accept + Worker Threads"]
        TC <-->|"Line-Delimited TCP"| TS
    end

    subgraph OS["Linux Kernel & POSIX APIs"]
        KSHM["shm_open · ftruncate · mmap · shm_unlink"]
        KSEM["sem_open · sem_wait · sem_timedwait · sem_post"]
        KSOCK["socket · bind · listen · accept · send · recv · pthread"]
    end

    LocalUI --> CM
    NetUI --> TC
    NetUI -.->|"Host Mode"| TS

    SHM --> KSHM
    SEM --> KSEM
    TC --> KSOCK
    TS --> KSOCK
```

---

## ⚙️ Under the Hood

### 1. Local IPC Memory & Synchronization
```text
/os_chat_shm (SharedChatData)
├── active_users     : int          (protected by /os_chat_init_sem)
├── slot_taken[2]    : bool[2]      (enforces max 2 concurrent processes)
├── q_0_to_1         : RingBuffer   (32 × Message, sync: /os_chat_q0to1_{empty,full,mutex})
└── q_1_to_0         : RingBuffer   (32 × Message, sync: /os_chat_q1to0_{empty,full,mutex})

struct Message { char sender[32]; char text[256]; int64_t timestamp; };
```

- **Producer (`push`):** `sem_empty.wait()` → `sem_mutex.wait()` → write `buffer[tail]` → `sem_mutex.post()` → `sem_full.post()`
- **Consumer (`pop`):** `sem_full.timeWait(200ms)` → `sem_mutex.wait()` → read `buffer[head]` → `sem_mutex.post()` → `sem_empty.post()`

### 2. Network Chat Wire Protocol
Messages are UTF-8 lines terminated by `\n` (max line length `4096` bytes; usernames `1–20` bytes, no spaces or `[ ]`).

| Client Sends | Server Response / Broadcast |
| :--- | :--- |
| *(On connect)* | `* Welcome User<N>! Commands: /name <new>, /users, /quit` |
| `<message>` | Broadcasts `[<username>]: <message>` to all clients |
| `/name <new>` | Validates & checks uniqueness → `* You are now <new>` + broadcasts `* <old> is now <new>` |
| `/users` | Sends `* Users online: <u1> <u2> ...` to requester |
| `/quit` | Closes client socket & broadcasts `* <username> left` |
| *(Server shutdown)* | Sends `* Server is shutting down` & closes all sockets cleanly |

---

## 📊 Local IPC vs. Network TCP

| Aspect | LocalChat (POSIX IPC) | NetworkChat (TCP Sockets) |
| :--- | :--- | :--- |
| **Scope** | Same Linux machine only | Localhost, LAN (Wi-Fi/Ethernet), or Internet |
| **OS Primitives** | `shm_open`, `mmap`, `sem_open`, `sem_timedwait` | `socket`, `bind`, `listen`, `accept`, `send`, `recv` |
| **Capacity** | 2 concurrent users (`slot_taken[2]`) | Unlimited multi-client (1 thread per client) |
| **Latency & Path** | Direct RAM copy via shared pages | Kernel TCP/IP stack + stream framing |
| **Synchronization** | 7 Named POSIX Semaphores across processes | In-process `std::mutex` + `std::atomic` |
| **Message Limits** | Fixed POD struct (`32 B` sender, `256 B` text) | Dynamic text stream (`4096 B` line, `20 B` name) |
| **Teardown** | Last leaving process unlinks shm & semaphores | Graceful socket shutdown & worker thread join |

---

## 📁 Project Structure

```text
os-chat-system/
├── LocalChat/
│   ├── include/
│   │   ├── ChatManager.h
│   │   ├── Message.h
│   │   ├── MessageQueue.h
│   │   ├── SemaphoreManager.h
│   │   └── SharedMemoryManager.h
│   └── src/
│       ├── ChatManager.cpp
│       ├── MessageQueue.cpp
│       ├── SemaphoreManager.cpp
│       └── SharedMemoryManager.cpp
├── NetworkChat/
│   ├── client/
│   │   ├── TcpClient.h
│   │   ├── TcpClient.cpp
│   │   └── main.cpp
│   └── server/
│       ├── TcpServer.h
│       ├── TcpServer.cpp
│       └── main.cpp
├── GUI/
│   ├── CMakeLists.txt
│   ├── CommonUI.h
│   ├── Home.h / Home.cpp
│   ├── main.cpp
│   ├── local/
│   │   ├── Local.h
│   │   └── Local.cpp
│   └── network/
│       ├── Network.h
│       └── Network.cpp
├── docs/
│   └── OS_Chat_System_Presentation.pptx
└── README.md
```

---

## 🛠️ Prerequisites & Build

### Install Dependencies (Linux)

**Fedora:**
```bash
sudo dnf install -y gcc-c++ cmake qt6-qtbase-devel
```

**Ubuntu / Debian:**
```bash
sudo apt update && sudo apt install -y g++ cmake qt6-base-dev
# (or qtbase5-dev if using Qt 5)
```

### Build the Unified Qt GUI (Recommended)
```bash
cmake -S GUI -B GUI/build
cmake --build GUI/build -j
./GUI/build/ChatGUI
```

### Build Standalone CLI Network Tools (Optional)
```bash
# TCP Server
g++ -std=c++17 -pthread NetworkChat/server/main.cpp NetworkChat/server/TcpServer.cpp -o NetworkChat/server/server
./NetworkChat/server/server 5000

# TCP Client
g++ -std=c++17 -pthread NetworkChat/client/main.cpp NetworkChat/client/TcpClient.cpp -o NetworkChat/client/client
./NetworkChat/client/client
```

---

## 🚀 How to Run & Test

### 1. Local Chat (IPC) — Two Windows on the Same Machine
1. Launch `./GUI/build/ChatGUI` in two terminals.
2. Select **Local Chat (IPC)** in both windows and enter two usernames.
3. Send messages back and forth (supports both English and Arabic RTL); opening a 3rd instance is safely rejected (`max 2 users`).

### 2. Network Chat (TCP) — Same Machine (2 Terminals)
1. **Terminal 1:** Launch `./GUI/build/ChatGUI` → **Network Chat (TCP)** → **Host Server** tab → enter a username & port (`5000`) → click **Start Server & Join**.
2. **Terminal 2:** Launch `./GUI/build/ChatGUI` → **Network Chat (TCP)** → **Join Server** tab → enter a different username, IP `127.0.0.1`, port `5000` → click **Connect**.

### 3. Network Chat (TCP) — Across Two Devices on the Same Wi-Fi / LAN
1. On the host machine, open port `5000/tcp` in the firewall:
   ```bash
   # Fedora (firewalld)
   sudo firewall-cmd --add-port=5000/tcp --permanent && sudo firewall-cmd --reload

   # Ubuntu (ufw)
   sudo ufw allow 5000/tcp
   ```
2. Start the server via the **Host Server** tab (or CLI `./NetworkChat/server/server 5000`).
3. From the second device, use the **LAN IP** shown in the Host dialog/sidebar (e.g., `192.168.1.x`) and port `5000`.

---

## 📄 Documentation

- **Project Presentation:** [docs/OS_Chat_System_Presentation.pptx](docs/OS_Chat_System_Presentation.pptx) — 12-slide defense deck covering architecture, POSIX IPC memory/semaphore design, TCP concurrency, comparison, challenges, and GUI design.

---

## 👥 Team

| Contributor | Role |
| :--- | :--- |
| **Ahmed Mohamed** | Local IPC Core (`LocalChat`), Multi-Threaded TCP Server (`TcpServer`), System Integration & Unified GUI |
| **Hannah Adel** | Multi-Threaded TCP Client (`TcpClient`) & Network Communication |
| **Haneen Elseidy** | Qt Widgets GUI Design System & Local IPC Chat Interface |
