/*
 * Virtual Node (VN) - C++ implementation
 * Lab 07: Socket Programming - Virtual Network Emulator
 *
 * Usage:
 *   ./virtual_node <ON_IP> <own_UDP_port> [own_IP]
 *
 * Example (node on port 5002):
 *   ./virtual_node 10.51.4.193 5002
 *
 * Protocol:
 *   CONNECT   (VN→ON, TCP): type(1) + IP(4) + UDPport(2)  = 7 bytes
 *   LINK-STATE (ON→VN, TCP): type(1) + N(1) + N×tuple(9)
 *     tuple = Alpha(1) + IP(4) + UDPport(2) + Cost(2)
 *   LSP        (VN↔VN, UDP): originID(1) + seqNum(4) + N_nbr(1) + N×[NbrID(1)+Cost(2)]
 */

#include <algorithm>
#include <arpa/inet.h>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <ifaddrs.h>
#include <map>
#include <netdb.h>
#include <netinet/in.h>
#include <set>
#include <string>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>
#include <vector>

// ─────────────────────────────────────────────────────────────────────────────
//  Protocol constants
// ─────────────────────────────────────────────────────────────────────────────
static const uint8_t  MSG_CONNECT     = 0x01;
static const uint8_t  MSG_LINK_STATE  = 0x02;
static const int      ON_TCP_PORT     = 5000;
static const int      LSP_PERIOD_SEC  = 15;      // flood LSP + print every 15s
static const int      INF             = INT_MAX / 2;
static const int      MAX_NODES       = 26;
static const int      MAX_UDP_BUF     = 4096;

// ─────────────────────────────────────────────────────────────────────────────
//  Data structures
// ─────────────────────────────────────────────────────────────────────────────

struct NodeInfo {
    bool     known      = false;
    uint32_t ip         = 0;    // network byte order
    uint16_t udp_port   = 0;    // host byte order
};

struct LinkEntry {
    int cost = -1;  // -1 = unknown/no link
};

// Global state
static int       my_idx     = -1;   // 0=A, 1=B, …
static uint16_t  my_udp_port = 0;
static uint32_t  my_ip_net  = 0;    // network byte order

static NodeInfo  nodes[MAX_NODES];
static int       num_nodes  = 0;

// Full-mesh adjacency as seen from LSP flood: adj[i][j] = cost or -1
static int  adj[MAX_NODES][MAX_NODES];

// LSP sequence numbers: last_seq[i] = last seqNum received from node i
static uint32_t last_seq[MAX_NODES];
static bool     has_lsp[MAX_NODES];   // whether we have LSP from node i

// Our own LSP sequence number
static uint32_t my_seq = 0;

// TCP socket to Oracle Node
static int tcp_sock = -1;
// UDP socket for LSP
static int udp_sock = -1;

// ─────────────────────────────────────────────────────────────────────────────
//  Utility: get own non-loopback IP
// ─────────────────────────────────────────────────────────────────────────────
static uint32_t get_own_ip_net() {
    struct ifaddrs *ifaddr, *ifa;
    if (getifaddrs(&ifaddr) == -1) {
        perror("getifaddrs");
        return 0;
    }
    uint32_t result = 0;
    for (ifa = ifaddr; ifa != NULL; ifa = ifa->ifa_next) {
        if (ifa->ifa_addr == NULL) continue;
        if (ifa->ifa_addr->sa_family != AF_INET) continue;
        struct sockaddr_in *sa = (struct sockaddr_in *)ifa->ifa_addr;
        uint32_t ip = ntohl(sa->sin_addr.s_addr);
        // skip loopback (127.x.x.x) and docker (172.x.x.x)
        if ((ip >> 24) == 127) continue;
        if ((ip >> 24) == 172) continue;
        result = sa->sin_addr.s_addr;   // keep in network byte order
        break;
    }
    freeifaddrs(ifaddr);
    return result;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Utility: recv_exact – read exactly n bytes from TCP socket
// ─────────────────────────────────────────────────────────────────────────────
static bool recv_exact(int fd, uint8_t *buf, int n) {
    int got = 0;
    while (got < n) {
        int r = recv(fd, buf + got, n - got, 0);
        if (r <= 0) return false;
        got += r;
    }
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Send CONNECT message to ON (over TCP)
// ─────────────────────────────────────────────────────────────────────────────
static void send_connect() {
    uint8_t buf[7];
    buf[0] = MSG_CONNECT;
    // write IP in network byte order (big endian) as 4 bytes
    memcpy(buf + 1, &my_ip_net, 4);
    // write UDP port in network byte order (big endian) as 2 bytes
    uint16_t port_net = htons(my_udp_port);
    memcpy(buf + 5, &port_net, 2);

    int sent = 0;
    while (sent < 7) {
        int r = send(tcp_sock, buf + sent, 7 - sent, 0);
        if (r <= 0) { perror("[VN] send CONNECT"); return; }
        sent += r;
    }
    char ip_str[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &my_ip_net, ip_str, sizeof(ip_str));
    printf("[VN] Sent CONNECT: IP=%s UDP=%u\n", ip_str, my_udp_port);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Read LINK-STATE message from ON (over TCP)
// ─────────────────────────────────────────────────────────────────────────────

// ─────────────────────────────────────────────────────────────────────────────
//  Better LINK-STATE reader (store tuples first, then process)
// ─────────────────────────────────────────────────────────────────────────────
struct LSMTuple {
    uint8_t  alpha;
    uint32_t ip_net;
    uint16_t udp_port;
    int      cost;
};

static bool read_link_state_v2() {
    uint8_t header[2];
    if (!recv_exact(tcp_sock, header, 2)) return false;
    if (header[0] != MSG_LINK_STATE) {
        printf("[VN] ERROR: expected LINK-STATE(0x02), got 0x%02x\n", header[0]);
        return false;
    }
    int n = header[1];

    std::vector<LSMTuple> tuples(n);
    for (int i = 0; i < n; i++) {
        uint8_t raw[9];
        if (!recv_exact(tcp_sock, raw, 9)) return false;
        tuples[i].alpha    = raw[0];
        memcpy(&tuples[i].ip_net, raw + 1, 4);
        tuples[i].udp_port = ntohs(*(uint16_t *)(raw + 5));
        tuples[i].cost     = (int)ntohs(*(uint16_t *)(raw + 7));
    }

    // Find self (cost==0)
    int new_idx = -1;
    for (auto &t : tuples) {
        if (t.cost == 0) {
            new_idx    = t.alpha;
            my_ip_net  = t.ip_net;
            my_udp_port = t.udp_port;
            break;
        }
    }

    if (new_idx < 0) {
        printf("[VN] ERROR: LINK-STATE has no self-tuple (cost=0)\n");
        return false;
    }
    my_idx = new_idx;

    // Reset our row in adj, keep other LSP-derived rows intact
    for (int j = 0; j < MAX_NODES; j++) {
        adj[my_idx][j] = -1;
        adj[j][my_idx] = -1;
    }
    adj[my_idx][my_idx] = 0;

    // Build pretty string and populate structures
    std::string state_str = std::string(1, 'A' + my_idx) + "=0";

    for (auto &t : tuples) {
        int alpha = t.alpha;
        if (alpha < MAX_NODES) {
            nodes[alpha].known    = true;
            nodes[alpha].ip       = t.ip_net;
            nodes[alpha].udp_port = t.udp_port;
            if (alpha >= num_nodes) num_nodes = alpha + 1;
        }
        if (t.cost > 0) {
            adj[my_idx][alpha] = t.cost;
            adj[alpha][my_idx] = t.cost;
            state_str += "," + std::string(1, 'A' + alpha) + "=" + std::to_string(t.cost);
        }
    }

    printf("[VN-%c] Neighbourhood: %s\n", 'A' + my_idx, state_str.c_str());
    fflush(stdout);
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Build & send LSP to all neighbours (over UDP)
// ─────────────────────────────────────────────────────────────────────────────
/*
 * LSP binary format:
 *   originID  (1B) – 0=A, 1=B, …
 *   seqNum    (4B) – big-endian uint32
 *   N_nbr     (1B) – number of neighbour entries
 *   [NbrID(1B) + Cost(2B)] × N_nbr
 */
static void send_lsp(int exclude_idx = -1) {
    if (my_idx < 0) return;

    // Count neighbours
    std::vector<std::pair<int,int>> nbrs;   // (idx, cost)
    for (int j = 0; j < MAX_NODES; j++) {
        if (j != my_idx && adj[my_idx][j] > 0) {
            nbrs.push_back({j, adj[my_idx][j]});
        }
    }

    my_seq++;

    // Build packet
    int pkt_size = 1 + 4 + 1 + (int)nbrs.size() * 3;
    std::vector<uint8_t> pkt(pkt_size);
    int offset = 0;

    pkt[offset++] = (uint8_t)my_idx;
    uint32_t seq_net = htonl(my_seq);
    memcpy(pkt.data() + offset, &seq_net, 4); offset += 4;
    pkt[offset++] = (uint8_t)nbrs.size();
    for (auto &nb : nbrs) {
        pkt[offset++] = (uint8_t)nb.first;
        uint16_t cost_net = htons((uint16_t)nb.second);
        memcpy(pkt.data() + offset, &cost_net, 2); offset += 2;
    }

    // Send to each neighbour via UDP
    for (auto &nb : nbrs) {
        int j = nb.first;
        if (j == exclude_idx) continue;
        if (!nodes[j].known) continue;

        struct sockaddr_in dest;
        memset(&dest, 0, sizeof(dest));
        dest.sin_family = AF_INET;
        dest.sin_port   = htons(nodes[j].udp_port);
        dest.sin_addr.s_addr = nodes[j].ip;

        // Send twice for reliability (as suggested in PDF)
        for (int repeat = 0; repeat < 2; repeat++) {
            sendto(udp_sock, pkt.data(), pkt.size(), 0,
                   (struct sockaddr *)&dest, sizeof(dest));
        }

        char ip_str[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &nodes[j].ip, ip_str, sizeof(ip_str));
        printf("[VN-%c] Sent LSP (seq=%u) to %c (%s:%u)\n",
               'A' + my_idx, my_seq, 'A' + j, ip_str, nodes[j].udp_port);
    }
    fflush(stdout);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Forward received LSP to neighbours (exclude sender)
// ─────────────────────────────────────────────────────────────────────────────
static void forward_lsp(const uint8_t *pkt, int pkt_size, int exclude_idx) {
    for (int j = 0; j < MAX_NODES; j++) {
        if (j == my_idx || j == exclude_idx) continue;
        if (adj[my_idx][j] <= 0) continue;
        if (!nodes[j].known) continue;

        struct sockaddr_in dest;
        memset(&dest, 0, sizeof(dest));
        dest.sin_family = AF_INET;
        dest.sin_port   = htons(nodes[j].udp_port);
        dest.sin_addr.s_addr = nodes[j].ip;

        for (int repeat = 0; repeat < 2; repeat++) {
            sendto(udp_sock, pkt, pkt_size, 0,
                   (struct sockaddr *)&dest, sizeof(dest));
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Dijkstra – compute shortest paths from my_idx
// ─────────────────────────────────────────────────────────────────────────────
static void run_dijkstra() {
    if (my_idx < 0 || num_nodes == 0) return;

    int dist[MAX_NODES];
    bool visited[MAX_NODES];
    int  prev[MAX_NODES];

    for (int i = 0; i < num_nodes; i++) {
        dist[i]    = INF;
        visited[i] = false;
        prev[i]    = -1;
    }
    dist[my_idx] = 0;

    for (int iter = 0; iter < num_nodes; iter++) {
        // Find unvisited node with smallest dist
        int u = -1;
        for (int i = 0; i < num_nodes; i++) {
            if (!visited[i] && (u == -1 || dist[i] < dist[u]))
                u = i;
        }
        if (u == -1 || dist[u] == INF) break;
        visited[u] = true;

        for (int v = 0; v < num_nodes; v++) {
            if (adj[u][v] <= 0) continue;
            int nd = dist[u] + adj[u][v];
            if (nd < dist[v]) {
                dist[v] = nd;
                prev[v] = u;
            }
        }
    }

    // Print routing table
    printf("\n[VN-%c] === Routing Table (Dijkstra) ===\n", 'A' + my_idx);
    printf("  %-8s %-12s %-10s %s\n", "Dest", "NextHop", "Cost", "Path");
    for (int v = 0; v < num_nodes; v++) {
        if (v == my_idx) continue;
        if (dist[v] == INF) {
            printf("  %-8c %-12s %-10s\n", 'A' + v, "UNREACHABLE", "INF");
            continue;
        }
        // Reconstruct path
        std::vector<int> path;
        for (int x = v; x != -1; x = prev[x]) path.push_back(x);
        std::reverse(path.begin(), path.end());

        // Next hop
        char next_hop = (path.size() > 1) ? ('A' + path[1]) : ('A' + v);

        std::string path_str;
        for (int x : path) path_str += std::string(1, 'A' + x) + "->";
        // Remove trailing "->" (each node appends "X->", so remove last 2 chars)
        if (path_str.size() >= 2) { path_str.pop_back(); path_str.pop_back(); }

        printf("  %-8c %-12c %-10d %s\n", 'A' + v, next_hop, dist[v], path_str.c_str());
    }
    printf("[VN-%c] === Known Full Topology ===\n", 'A' + my_idx);
    for (int i = 0; i < num_nodes; i++) {
        for (int j = i + 1; j < num_nodes; j++) {
            if (adj[i][j] > 0) {
                printf("  %c--%c : %d\n", 'A' + i, 'A' + j, adj[i][j]);
            }
        }
    }
    printf("\n");
    fflush(stdout);
}

// ─────────────────────────────────────────────────────────────────────────────
//  Handle incoming LSP (from UDP)
// ─────────────────────────────────────────────────────────────────────────────
static void handle_lsp(const uint8_t *pkt, int pkt_size, struct sockaddr_in *src_addr) {
    if (pkt_size < 6) return;  // too short

    int origin_idx = pkt[0];  // 0=A…
    uint32_t seq_net;
    memcpy(&seq_net, pkt + 1, 4);
    uint32_t seq = ntohl(seq_net);
    int n_nbr = pkt[5];

    if (origin_idx >= MAX_NODES) return;
    if (origin_idx == my_idx) return;  // our own LSP echoed back

    // Duplicate check
    if (has_lsp[origin_idx] && seq <= last_seq[origin_idx]) {
        // Duplicate or old – drop silently
        return;
    }

    has_lsp[origin_idx]    = true;
    last_seq[origin_idx]   = seq;

    printf("[VN-%c] Got LSP from %c (seq=%u, %d nbrs)\n",
           'A' + my_idx, 'A' + origin_idx, seq, n_nbr);

    // Parse neighbour list and update adj
    // First, clear existing adj entries for this origin
    for (int j = 0; j < MAX_NODES; j++) {
        if (j != origin_idx)
            adj[origin_idx][j] = -1;
    }
    adj[origin_idx][origin_idx] = 0;

    int offset = 6;
    for (int i = 0; i < n_nbr && offset + 2 < pkt_size; i++) {
        int nbr_idx = pkt[offset++];
        uint16_t cost_net;
        memcpy(&cost_net, pkt + offset, 2); offset += 2;
        int cost = (int)ntohs(cost_net);
        if (nbr_idx < MAX_NODES) {
            adj[origin_idx][nbr_idx] = cost;
            adj[nbr_idx][origin_idx] = cost;  // symmetric
        }
        if (nbr_idx >= num_nodes) num_nodes = nbr_idx + 1;
        printf("[VN-%c]   %c--%c : %d\n", 'A' + my_idx, 'A' + origin_idx, 'A' + nbr_idx, cost);
    }
    if (origin_idx >= num_nodes) num_nodes = origin_idx + 1;

    // Forward to all neighbours except the one who sent it
    // Determine sender's node index by matching IP+port
    int sender_idx = -1;
    for (int j = 0; j < MAX_NODES; j++) {
        if (nodes[j].known &&
            nodes[j].ip == src_addr->sin_addr.s_addr &&
            nodes[j].udp_port == ntohs(src_addr->sin_port)) {
            sender_idx = j;
            break;
        }
    }
    forward_lsp(pkt, pkt_size, sender_idx);

    // Run Dijkstra with updated topology
    run_dijkstra();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Main event loop
// ─────────────────────────────────────────────────────────────────────────────
int main(int argc, char *argv[]) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <ON_IP> <own_UDP_port> [own_IP]\n", argv[0]);
        return 1;
    }

    const char *on_ip_str  = argv[1];
    my_udp_port            = (uint16_t)atoi(argv[2]);

    // Only look for explicit IP if provided as 3rd arg, otherwise auto-detect
    if (argc >= 4) {
        inet_pton(AF_INET, argv[3], &my_ip_net);
    } else {
        my_ip_net = get_own_ip_net();
    }

    // Sanity check: do not use loopback
    uint32_t ip_host = ntohl(my_ip_net);
    if ((ip_host >> 24) == 127) {
        fprintf(stderr, "[VN] ERROR: loopback IP detected – use a real interface IP\n");
        return 1;
    }

    // Init adjacency matrix
    for (int i = 0; i < MAX_NODES; i++) {
        for (int j = 0; j < MAX_NODES; j++) {
            adj[i][j] = (i == j) ? 0 : -1;
        }
        has_lsp[i]  = false;
        last_seq[i] = 0;
    }

    char own_ip_str[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &my_ip_net, own_ip_str, sizeof(own_ip_str));
    printf("[VN] Starting. Own IP=%s UDP_port=%u\n", own_ip_str, my_udp_port);
    printf("[VN] Connecting to Oracle Node at %s:%d\n", on_ip_str, ON_TCP_PORT);

    // ── UDP socket ─────────────────────────────
    udp_sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (udp_sock < 0) { perror("[VN] UDP socket"); return 1; }
    {
        int opt = 1;
        setsockopt(udp_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    }
    struct sockaddr_in udp_addr;
    memset(&udp_addr, 0, sizeof(udp_addr));
    udp_addr.sin_family      = AF_INET;
    udp_addr.sin_port        = htons(my_udp_port);
    udp_addr.sin_addr.s_addr = my_ip_net;
    if (bind(udp_sock, (struct sockaddr *)&udp_addr, sizeof(udp_addr)) < 0) {
        perror("[VN] UDP bind");
        fprintf(stderr, "[VN] ERROR: Could not bind UDP port %u on %s\n", my_udp_port, own_ip_str);
        return 1;
    }
    printf("[VN] UDP socket bound to %s:%u\n", own_ip_str, my_udp_port);

    // ── TCP connection to Oracle Node ──────────
    tcp_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (tcp_sock < 0) { perror("[VN] TCP socket"); return 1; }
    {
        struct sockaddr_in on_addr;
        memset(&on_addr, 0, sizeof(on_addr));
        on_addr.sin_family = AF_INET;
        on_addr.sin_port   = htons(ON_TCP_PORT);
        if (inet_pton(AF_INET, on_ip_str, &on_addr.sin_addr) <= 0) {
            fprintf(stderr, "[VN] Invalid ON IP: %s\n", on_ip_str);
            return 1;
        }
        if (connect(tcp_sock, (struct sockaddr *)&on_addr, sizeof(on_addr)) < 0) {
            perror("[VN] TCP connect to ON");
            return 1;
        }
    }
    printf("[VN] TCP connected to Oracle Node\n");

    // ── Send CONNECT ───────────────────────────
    send_connect();

    // ── Event loop ─────────────────────────────
    (void)time(NULL);  // timer handled by select timeout
    bool got_link_state  = false;

    while (true) {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(tcp_sock, &rfds);
        FD_SET(udp_sock, &rfds);
        int maxfd = std::max(tcp_sock, udp_sock);

        // Timer for periodic LSP flood
        struct timeval tv;
        tv.tv_sec  = LSP_PERIOD_SEC;
        tv.tv_usec = 0;

        int ready = select(maxfd + 1, &rfds, NULL, NULL, &tv);
        if (ready < 0) {
            perror("[VN] select");
            break;
        }

        if (ready == 0) {
            // Timeout – periodic LSP flood
            if (got_link_state && my_idx >= 0) {
                printf("[VN-%c] Periodic LSP flood (seq=%u+1)\n", 'A' + my_idx, my_seq);
                send_lsp();
                run_dijkstra();
            }
            continue;
        }

        // ── TCP: LINK-STATE from Oracle Node ──
        if (FD_ISSET(tcp_sock, &rfds)) {
            bool ok = read_link_state_v2();
            if (!ok) {
                printf("[VN] Oracle Node disconnected or error. Exiting.\n");
                break;
            }
            got_link_state = true;

            // Flood own LSP to all neighbours
            if (my_idx >= 0) {
                send_lsp();
                run_dijkstra();
            }
        }

        // ── UDP: LSP from neighbours ──────────
        if (FD_ISSET(udp_sock, &rfds)) {
            uint8_t buf[MAX_UDP_BUF];
            struct sockaddr_in src_addr;
            socklen_t src_len = sizeof(src_addr);
            int n = recvfrom(udp_sock, buf, sizeof(buf), 0,
                             (struct sockaddr *)&src_addr, &src_len);
            if (n > 0) {
                handle_lsp(buf, n, &src_addr);
            }
        }
    }

    close(tcp_sock);
    close(udp_sock);
    return 0;
}
