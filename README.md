# 🧅 Toralizer

> **Route any program's TCP connections through the Tor network using SOCKSv4 — no root required.**

Toralizer is a lightweight shared library written in C that transparently intercepts `connect()` system calls via `LD_PRELOAD` and tunnels them through a local Tor SOCKS4 proxy. Any program you launch with it will automatically route its TCP traffic through the Tor network without any modification to the program itself.

---

## 📐 How It Works

```
Your Program
     │
     │  connect("example.com", 80)
     ▼
 LD_PRELOAD hook  ←── toralize.so intercepts the call
     │
     │  Opens a raw TCP socket to Tor (127.0.0.1:9050)
     │  Sends a SOCKSv4 CONNECT request
     ▼
  Tor Daemon (127.0.0.1:9050)
     │
     │  Routes through onion network
     ▼
 Destination Server
```

### The `LD_PRELOAD` Trick

`LD_PRELOAD` is a Linux environment variable that tells the dynamic linker to load a specified shared library **before** any other library — including `libc`. This allows Toralizer to define its own `connect()` function that shadows the standard one.

When your program calls `connect()`:
1. The linker resolves it to **Toralizer's** `connect()` first.
2. Toralizer first connects to the **Tor proxy** (not the destination).
3. It negotiates a SOCKSv4 tunnel through Tor to the actual destination.
4. It uses `dup2()` to replace the original socket descriptor with the tunneled one.
5. Returns `0` (success) — the calling program is completely unaware of the detour.

---

## 📡 SOCKSv4 Protocol

Toralizer implements the **SOCKSv4 CONNECT** command. The handshake works as follows:

### Request (Client → Proxy)

```
+----+----+----------+----------+-----------+------+
| VN | CD | DSTPORT  |  DSTIP   |  USERID   | NULL |
+----+----+----------+----------+-----------+------+
  1    1       2          4       variable     1
```

| Field      | Size    | Value              | Description                        |
|------------|---------|--------------------|------------------------------------|
| `VN`       | 1 byte  | `4`                | SOCKS version number               |
| `CD`       | 1 byte  | `1`                | Command: CONNECT                   |
| `DSTPORT`  | 2 bytes | target port        | Destination port (network order)   |
| `DSTIP`    | 4 bytes | target IPv4        | Destination IP (network order)     |
| `USERID`   | variable| `"toraliz"`        | Null-terminated user identifier    |
| `NULL`     | 1 byte  | `0x00`             | End of USERID field                |

### Response (Proxy → Client)

```
+----+----+----------+----------+
| VN | CD | DSTPORT  |  DSTIP   |
+----+----+----------+----------+
  1    1       2          4
```

| Field     | Size    | Description                                   |
|-----------|---------|-----------------------------------------------|
| `VN`      | 1 byte  | Version (ignored in SOCKS4 response)          |
| `CD`      | 1 byte  | Response code: **`90`** = granted, else error |
| `DSTPORT` | 2 bytes | Ignored                                        |
| `DSTIP`   | 4 bytes | Ignored                                        |

A response code of `90` means the tunnel was established successfully.

---

## 🗂️ Project Structure

```
toralizer/
├── toralize.h      # Type definitions, structs, macros, constants
├── toralize.c      # Core logic: request builder + connect() hook
├── Makefile        # Build recipe (shared library)
└── toralize.so     # Compiled shared library (output)
```

### `toralize.h`

Defines:
- Custom fixed-width integer typedefs (`int8`, `int16`, `int32`) using unsigned C types.
- `PROXY` — the Tor daemon address (`127.0.0.1`).
- `PROXYPORT` — the Tor SOCKS port (`9050`).
- `USERNAME` — the userid sent in the SOCKSv4 request (`"toraliz"`).
- `struct proxy_request` — the SOCKSv4 request packet layout.
- `struct proxy_response` — the SOCKSv4 response packet layout.
- `reqsize` / `ressize` — `sizeof` macros for packet structs.

### `toralize.c`

Contains two functions:

#### `Req *request(struct sockaddr_in *sock2)`
Builds and returns a heap-allocated `proxy_request` packet populated with:
- Version `4`, command `1` (CONNECT).
- The destination port and IP copied directly from the intercepted `sockaddr_in`.
- The userid string `"toraliz"`.

#### `int connect(int s2, const struct sockaddr *sock2, socklen_t addrlen)`
The hooked `connect()` function. Steps:
1. Resolves the **real** `connect()` from `libc` via `dlsym(RTLD_NEXT, "connect")`.
2. Opens a new TCP socket to the Tor proxy (`127.0.0.1:9050`).
3. Calls the real `connect()` to reach the Tor daemon.
4. Builds a SOCKSv4 request for the original destination.
5. Writes the request packet to the proxy socket.
6. Reads and validates the SOCKSv4 response (`cd == 90`).
7. Uses `dup2(s, s2)` to make the original socket descriptor point to the tunneled connection.
8. Returns `0` on success.

---

## ⚙️ Build

Requires: `gcc`, `libdl`, Tor daemon installed and running.

```bash
make
```

This runs:
```bash
gcc toralize.c -o toralize.so -fPIC -shared -ldl -D_GNU_SOURCE
```

| Flag          | Purpose                                                       |
|---------------|---------------------------------------------------------------|
| `-fPIC`       | Position-Independent Code — required for shared libraries     |
| `-shared`     | Produce a `.so` shared library instead of an executable       |
| `-ldl`        | Link against `libdl` for `dlsym()` / `RTLD_NEXT` support     |
| `-D_GNU_SOURCE` | Enable GNU extensions (needed for `RTLD_NEXT`)              |

---

## 🚀 Usage

Make sure the **Tor daemon is running** and listening on port `9050`:

```bash
# Start Tor (if not already running)
tor &

# Use toralizer with any program
LD_PRELOAD=./toralize.so curl http://check.torproject.org
LD_PRELOAD=./toralize.so wget http://example.com
LD_PRELOAD=./toralize.so nc 93.184.216.34 80
```

> ⚠️ You must use **IP addresses**, not hostnames (see Limitations below).

---

## ⚠️ Limitations

### ❌ No DNS Resolution

This is the primary limitation of the current implementation.

**Root Cause:** Toralizer uses **SOCKSv4**, which only supports IPv4 addresses in the `DSTIP` field. It does **not** support passing a hostname to the proxy. DNS resolution still happens **locally on your machine**, which:

1. **Leaks your DNS queries** — the hostname lookup bypasses Tor entirely.
2. **Breaks many programs** — programs that pass a hostname `struct sockaddr_in` with an unresolved address will fail.

**SOCKSv4a** (an extension to SOCKSv4) and **SOCKSv5** both support remote hostname resolution, which would eliminate this leak. Tor itself fully supports SOCKSv4a and SOCKSv5 on port `9050`.

**Workaround:** Always pass resolved IPv4 addresses directly to programs when using Toralizer.

| Protocol  | Remote DNS | Supported by Toralizer |
|-----------|------------|------------------------|
| SOCKSv4   | ❌ No      | ✅ Yes (current)        |
| SOCKSv4a  | ✅ Yes     | ❌ Not yet              |
| SOCKSv5   | ✅ Yes     | ❌ Not yet              |

### Other Limitations

- **TCP only** — SOCKSv4 only proxies TCP connections. UDP traffic is not intercepted.
- **IPv4 only** — `DSTIP` is a 4-byte field; no IPv6 support.
- **No authentication** — The userid field is a static string; there is no real authentication mechanism.
- **Some programs bypass `connect()`** — Programs that use raw sockets or other low-level syscalls directly won't be intercepted.

---

## 🔒 Security Notes

- All TCP connections from the hooked program are routed through Tor's onion network, masking your real IP address.
- DNS queries are **not** anonymized (see above). For full anonymity, use `tor` with a DNS resolver that routes through SOCKS (e.g., `torsocks` for a production-grade solution).
- The `USERNAME` field sent in the SOCKSv4 request is always `"toraliz"` and is not used for authentication by Tor.

---

## 💡 Possible Future Improvements

- [ ] Implement **SOCKSv4a** to support remote hostname resolution and eliminate DNS leaks.
- [ ] Implement **SOCKSv5** for full feature parity (auth, UDP, IPv6).
- [ ] Add error message mapping for SOCKSv4 response codes (`91`, `92`, `93`).
- [ ] Add a configurable proxy address/port via environment variables.
- [ ] Support IPv6 addresses.

---

## 📚 References

- [SOCKSv4 Protocol Specification](http://www.openssh.com/txt/socks4.protocol)
- [SOCKSv4a Extension](http://www.openssh.com/txt/socks4a.protocol)
- [Tor Project](https://www.torproject.org/)
- [`LD_PRELOAD` — Linux man page](https://man7.org/linux/man-pages/man8/ld.so.8.html)
- [`dlsym(3)` — Linux man page](https://man7.org/linux/man-pages/man3/dlsym.3.html)
