
## Directory Structure

```
assignment/
├── Makefile                   ← top-level build + run targets
├── README.md
├── oracle-node-config.txt     ← default config (5-node example)
├── configs/
│   ├── simple_5node.txt       ← 5-node network (assignment example)
│   ├── linear_3node.txt       ← 3-node chain (minimal test)
│   ├── ring_4node.txt         ← 4-node ring (tests Dijkstra path choice)
│   ├── island_4node.txt       ← 1 isolated node (tests UNREACHABLE)
│   └── two_islands_5node.txt  ← partitioned graph (2 disconnected groups)
├── oracle_node/
│   └── oracle_node.py
└── virtual_node/
    └── virtual_node.cpp
```

---

## Build

```bash
make build   # compiles virtual_node/virtual_node.cpp → virtual_node/virtual_node
make clean   # removes the compiled binary
```

---

## Running

You need **one terminal per process** — one for ON, one per VN.

### Step 1 — Start the Oracle Node first

```bash
make run-on                                   # uses oracle-node-config.txt
make run-on CONFIG=configs/linear_3node.txt   # custom config
```

Wait until you see: `waiting for VNs on <ip>:5000`

### Step 2 — Start Virtual Nodes (one per terminal)

```bash
make run-vn-a    # VN-A on UDP port 6000
make run-vn-b    # VN-B on UDP port 6001
make run-vn-c    # VN-C on UDP port 6002
make run-vn-d    # VN-D on UDP port 6003
make run-vn-e    # VN-E on UDP port 6004
```

The Oracle Node waits until **all** expected VNs connect, then broadcasts topology. Each VN floods LSPs and prints its routing table.

```bash
# Override ON IP if auto-detection fails:
make run-vn-a ON_IP=10.26.112.223
```

---

## Config File Format

Specifies the topology as the **upper-right triangle** of a symmetric cost matrix.

- Each row = costs from that node to all higher-indexed nodes
- `-1` = no link
- Lines starting with `#` and blank lines are ignored
- Leading tabs are fine (used for visual alignment)



## Protocol

### CONNECT (VN → ON, TCP)
Sent immediately after a VN connects to the Oracle Node.

| Field    | Size    | Value / Description         |
|----------|---------|-----------------------------|
| type     | 1 byte  | `0x01`                      |
| IP       | 4 bytes | VN's own IP (network order) |
| UDP port | 2 bytes | VN's UDP port               |

### LINK-STATE (ON → VN, TCP)
Sent by Oracle Node to each VN once all are connected, and again on config reload.

| Field       | Size          | Value / Description                        |
|-------------|---------------|--------------------------------------------|
| type        | 1 byte        | `0x02`                                     |
| N           | 1 byte        | number of tuples that follow               |
| N × tuple   | 9 bytes each  | node_id(1) + IP(4) + UDP_port(2) + cost(2) |

The VN's own entry always has `cost = 0`.

### LSP — Link-State Packet (VN ↔ VN, UDP)
Flooded between VNs to share topology information.

| Field      | Size          | Description                        |
|------------|---------------|------------------------------------|
| originID   | 1 byte        | index of the node that created LSP |
| seqNum     | 4 bytes       | increments each time; used to detect duplicates |
| N_nbr      | 1 byte        | number of neighbours listed        |
| N × entry  | 3 bytes each  | neighbour_id(1) + cost(2)          |

---

## Oracle Node — Code Walkthrough (`oracle_node.py`)

### `parse_config(filepath)`
Reads the config file line by line, ignoring comments and blank lines. Converts each row of the upper-triangle matrix into a full symmetric `adj[i][j]` cost matrix. Returns `(num_nodes, adj)`. `num_nodes` is inferred as `len(rows) + 1`.

### `build_link_state_msg(node_idx, vn_info, adj, num_nodes)`
Builds the binary LINK-STATE message for a specific VN. It first adds the VN's own entry (cost=0), then adds one tuple per neighbour that has `cost > 0` **and** is already connected (IP and port are known). Packs everything using Python's `struct.pack` in big-endian (`!`) format.

### `send_all(sock, data)`
A reliable send wrapper. Python's `sock.send()` may not send all bytes in one call, so this loops until every byte is sent. Raises an error if the socket breaks mid-send.

### `recv_exact(sock, n)`
Reads exactly `n` bytes from a socket, looping as needed. Returns `None` if the connection is closed before all bytes arrive. Used everywhere for framing.

### `read_connect_message(sock)`
Reads the 7-byte CONNECT message from a VN: 1 byte type + 4 bytes IP + 2 bytes UDP port. Returns `(ip_int, udp_port)` or `None` on failure.

### `get_own_ip()`
Detects the machine's outgoing IP address. Creates a UDP socket, calls `connect("8.8.8.8", 80)` — this doesn't send any packet, it just makes the OS pick the right local interface — then reads back the IP with `getsockname()`. Falls back to `hostname -I` if that fails.

### `_sock_to_idx(sock, vn_socks)`
Reverse lookup: given a socket object, returns the node index (0=A, 1=B, …) it belongs to. Used when `select()` tells us a socket is readable.

### `_broadcast_link_state(vn_socks, vn_info, adj, num_nodes)`
Iterates over all connected VNs and sends each one its personalised LINK-STATE message. Called when all VNs are connected, and again whenever the config file changes on disk.

### `main()` — Oracle Node
This is the core event loop. Here is exactly what it does step by step:

1. **Parse args**: reads the config file path from `sys.argv[1]`.
2. **Parse config**: calls `parse_config()` to get `num_nodes` and the full `adj` matrix. Prints the adjacency list to the terminal.
3. **Create TCP listen socket**: binds to the machine's own IP on port 5000. Calls `listen()` so VNs can connect.
4. **Event loop** using `select()`:
   - `select()` monitors all sockets (listener + all connected VN sockets) for readability. It blocks until at least one socket is ready, with a 1-second timeout.
   - **New connection** (listener is readable): calls `accept()`. Assigns the next available index (`next_idx`) to the new VN, adds it to `vn_socks` and `readable_sockets`.
   - **Existing VN readable**: reads a CONNECT message from it. Stores the VN's IP and UDP port in `vn_info[idx]`. If **all** VNs have now sent their CONNECT, sets `all_connected = True` and calls `_broadcast_link_state()`.
   - **Socket error** (exceptional set): cleans up the broken socket and removes it.
5. **Config file watch**: every 2 seconds, checks the file's modification time (`os.stat().st_mtime`). If it changed, re-parses and calls `_broadcast_link_state()` again with the new costs.

---

## Virtual Node — Code Walkthrough (`virtual_node.cpp`)

### Global state
- `adj[MAX_NODES][MAX_NODES]` — the topology table. `adj[i][j]` is the known link cost between node i and j. `-1` means no link.
- `nodes[MAX_NODES]` — stores the IP and UDP port of each known node (learned from LINK-STATE).
- `last_seq[MAX_NODES]` / `has_lsp[MAX_NODES]` — sequence number tracking for duplicate LSP suppression.
- `my_idx`, `my_udp_port`, `my_ip_net` — this VN's own identity.
- `tcp_sock` — connection to Oracle Node.
- `udp_sock` — socket for sending/receiving LSPs from other VNs.

### `get_own_ip_net()`
Uses `getifaddrs()` to iterate over all network interfaces and picks the first non-loopback, non-172.x IPv4 address. Returns the IP in network byte order.

### `recv_exact(fd, buf, n)`
Loops calling `recv()` until exactly `n` bytes are read. Needed because TCP is a stream — a single `recv()` may return fewer bytes than requested.

### `udp_send(pkt, sz, j)`
Sends a UDP packet to node `j` using its stored IP and UDP port. Sends the packet **twice** to compensate for possible UDP loss.

### `send_connect()`
Builds the 7-byte CONNECT message (type=0x01 + IP + UDP port) and sends it to the Oracle Node over TCP. This tells the ON who this VN is.

### `read_link_state()`
Reads the LINK-STATE message from the Oracle Node over TCP:
1. Reads 2-byte header (type + N tuples).
2. Reads N × 9-byte tuples.
3. Finds the tuple with `cost = 0` — that's this VN's own entry, which tells it its assigned index (`my_idx`).
4. Populates `nodes[]` with IP/port info and `adj[]` with neighbour costs.
5. Prints the neighbourhood summary.

### `send_lsp(exclude)`
Builds an LSP packet for this VN: increments `my_seq`, lists all current neighbours and their costs. Sends the LSP to every neighbour **except** `exclude` (used to avoid sending back to the node that triggered this). Calls `udp_send()` for each neighbour.

### `forward_lsp(pkt, sz, exclude)`
When a VN receives an LSP from another node, it re-floods it to all its neighbours except: itself and the node it received the LSP from (`exclude`). This is controlled flooding — stops broadcast storms.

### `run_dijkstra()`
Runs standard Dijkstra's shortest-path algorithm over the `adj[][]` table. For each destination:
- Finds the minimum-cost unvisited node iteratively.
- Traces back the path using `prev[]` array.
- Prints the routing table (Dest, NextHop, Cost, Path) and the full topology (all known edges).

### `handle_lsp(pkt, sz, src)`
Called when a UDP packet arrives from another VN:
1. Parses the LSP header (originID, seqNum, N_nbr).
2. **Duplicate check**: if `seq ≤ last_seq[origin]`, drops the packet silently.
3. Updates `adj[origin][...]` with the advertised neighbour costs.
4. Identifies the sender (by matching `src` IP+port against `nodes[]`) to use as the `exclude` for forwarding.
5. Calls `forward_lsp()` then `run_dijkstra()`.

### `main()` — Virtual Node
This is the core event loop. Here is exactly what it does step by step:

1. **Parse args**: reads `ON_IP` and `UDP_port` from command line. Optionally takes `own_IP` as a third argument (otherwise auto-detects using `get_own_ip_net()`).
2. **Init data structures**: all `adj[i][j]` set to `-1` (no link), diagonal set to `0` (self-cost), sequence numbers cleared.
3. **Create UDP socket**: binds to `my_ip_net:my_udp_port` — this is how other VNs reach this node.
4. **Create TCP socket**: connects to `ON_IP:5000` (the Oracle Node). If `connect()` fails the Oracle Node isn't running yet.
5. **Send CONNECT**: calls `send_connect()` to register with the Oracle Node.
6. **Event loop** using `select()` with a 15-second timeout:
   - **TCP readable** (Oracle Node sent something): calls `read_link_state()`. On success, immediately calls `send_lsp()` then `run_dijkstra()`. If `read_link_state()` returns false, the Oracle Node has closed the connection — VN exits.
   - **UDP readable** (another VN sent an LSP): reads the packet with `recvfrom()`, calls `handle_lsp()` which updates topology and reruns Dijkstra.
   - **Timeout (15 seconds, no activity)**: periodic re-flood — calls `send_lsp()` then `run_dijkstra()` to keep the network state alive.
7. **Cleanup**: closes both sockets on exit.

---

## How It All Fits Together

```
1. ON starts, reads config, waits on TCP :5000
2. VN connects via TCP → sends CONNECT (IP + UDP port)
3. When all VNs connected → ON sends LINK-STATE to each
4. Each VN reads LINK-STATE → knows its index + neighbours
5. Each VN sends LSP to all neighbours over UDP
6. VNs receive each other's LSPs → update topology → run Dijkstra
7. Every 15s → VNs re-flood LSPs (keepalive)
8. If config changes on disk → ON reloads + re-sends LINK-STATE → step 4 again
```

---

## Quick Test Guide

| Config | Terminals needed | What to verify |
|---|---|---|
| `linear_3node.txt` | 4 (1 ON + 3 VN) | A reaches C via B; cost = 7 |
| `ring_4node.txt` | 5 (1 ON + 4 VN) | A reaches D via B→C→D (cost 6), not direct (cost 8) |
| `island_4node.txt` | 5 (1 ON + 4 VN) | D shows UNREACHABLE for A, B, C |
| `two_islands_5node.txt` | 6 (1 ON + 5 VN) | A,B see C,D,E as UNREACHABLE and vice-versa |
| `simple_5node.txt` | 6 (1 ON + 5 VN) | Full 5-node assignment topology |

---

## `struct.pack` Format Strings Explained

Python's `struct.pack(fmt, val1, val2, ...)` converts Python values into raw bytes using a format string. This is how the binary protocol messages are built.

### The `!` prefix — byte order

```python
struct.pack('!BB', MSG_LINK_STATE, n)
#            ^
#            ! = network byte order (big-endian)
```

Computers can store multi-byte numbers in two orders:
- **Little-endian**: least significant byte first (x86 CPUs do this by default)
- **Big-endian / network order**: most significant byte first (the internet standard)

`!` forces big-endian so both sides (Python ON and C++ VN) agree on byte order regardless of the machine. In C++ the equivalent is `htons()` / `htonl()` (host-to-network-short/long).

---

### Format characters — what each letter means

| Character | C type     | Python type | Size    | Used for |
|-----------|------------|-------------|---------|----------|
| `B`       | `uint8_t`  | integer     | 1 byte  | message type, node ID, count |
| `H`       | `uint16_t` | integer     | 2 bytes | UDP port, link cost |
| `I`       | `uint32_t` | integer     | 4 bytes | IPv4 address |

---

### Breaking down each `pack` call

```python
msg = struct.pack('!BB', MSG_LINK_STATE, n)
```
- `!` — network byte order
- `B` — 1 byte: the message type (`0x02`)
- `B` — 1 byte: `n`, the number of tuples that follow
- Result: 2 bytes total → `[0x02][n]`

---

```python
msg += struct.pack('!B', node_id)
```
- `B` — 1 byte: the node's index (0=A, 1=B, 2=C, …)
- Result: 1 byte → `[node_id]`

---

```python
msg += struct.pack('!I', ip_int)
```
- `I` — 4 bytes (unsigned int): the IPv4 address as a 32-bit integer
- e.g. `10.26.112.223` → `0x0A1A70DF` → stored as `[0x0A][0x1A][0x70][0xDF]`
- Result: 4 bytes

---

```python
msg += struct.pack('!H', udp_port)
msg += struct.pack('!H', cost)
```
- `H` — 2 bytes (unsigned short): port number or link cost
- e.g. port `6000` → `[0x17][0x70]`
- Result: 2 bytes each

---

### Full LINK-STATE message layout (per tuple)

```
Byte 0      : 0x02          (MSG_LINK_STATE, format: B)
Byte 1      : N             (number of tuples, format: B)
── per tuple (9 bytes each) ──────────────────────────
Byte 0      : node_id       (format: B, 1 byte)
Bytes 1–4   : ip_int        (format: I, 4 bytes)
Bytes 5–6   : udp_port      (format: H, 2 bytes)
Bytes 7–8   : cost          (format: H, 2 bytes)
```

Total size = `2 + N × 9` bytes.

---

### Unpacking on the C++ side

The C++ VN reads the exact same bytes in the same order using `memcpy` + `ntohs`/`ntohl` (network-to-host conversions):

```cpp
uint8_t raw[9];
recv_exact(tcp_sock, raw, 9);

uint8_t  node_id  = raw[0];
uint32_t ip_net   = *(uint32_t*)(raw + 1);   // still in network order
uint16_t udp_port = ntohs(*(uint16_t*)(raw + 5));  // convert to host order
uint16_t cost     = ntohs(*(uint16_t*)(raw + 7));
```

`ntohs` = network-to-host-short (2 bytes), `ntohl` = network-to-host-long (4 bytes). These are the C++ equivalents of Python's `!` prefix.
