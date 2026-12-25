# ============================================================
#  Virtual Network Emulator — top-level Makefile
#  Usage examples are in the README and the configs/ directory
# ============================================================

CXX      = g++
CXXFLAGS = -std=c++14 -Wall -Wextra -O2

# ── paths ────────────────────────────────────────────────────
VN_SRC  = virtual_node/virtual_node.cpp
VN_BIN  = virtual_node/virtual_node

ON_SCRIPT = oracle_node/oracle_node.py

# ── default config (override on command line: make run-on CONFIG=configs/linear.txt)
CONFIG  ?= oracle-node-config.txt

# ── Oracle-Node IP
# If ON_IP is not set on the command line, it is detected at recipe-time
# by _detect_ip below (multiple fallbacks).  Override with: make run-vn-a ON_IP=1.2.3.4
ON_IP ?=

# ── UDP base port; each VN gets BASE_PORT + node-index (A=0,B=1,…)
BASE_PORT ?= 6000

# ============================================================
.PHONY: all build clean _check-ip \
        run-on \
        run-vn-a run-vn-b run-vn-c run-vn-d run-vn-e \
        help

# ── build ────────────────────────────────────────────────────
all: build

build: $(VN_BIN)

$(VN_BIN): $(VN_SRC)
	$(CXX) $(CXXFLAGS) -o $@ $<

# ── IP detection helper (runs inside each recipe, not at parse time) ─────────
# Priority: 1) ON_IP from command line  2) ip route  3) hostname -I  4) error
define _detect_ip
$$(if $(ON_IP),$(ON_IP), \
  $$(shell ip route get 1.1.1.1 2>/dev/null | awk '/src/{for(i=1;i<=NF;i++) if($$i=="src") print $$(i+1)}' | head -1) )
endef

# We resolve the IP once per run-vn-* target via a shell snippet.
_ON_IP = $(strip $(ON_IP))
ifeq ($(_ON_IP),)
  _ON_IP := $(shell ip route get 1.1.1.1 2>/dev/null | awk '/src/{for(i=1;i<=NF;i++) if($$i=="src") print $$(i+1)}' | head -1)
endif
ifeq ($(_ON_IP),)
  _ON_IP := $(shell hostname -I 2>/dev/null | awk '{for(i=1;i<=NF;i++) if($$i !~ /^127\./ && $$i !~ /^172\./) {print $$i; exit}}')
endif

# ── run helpers ──────────────────────────────────────────────
# Start the Oracle Node (runs in the foreground; use a separate terminal)
run-on:
	python3 $(ON_SCRIPT) $(CONFIG)

# Start individual Virtual Nodes
# Each picks its own UDP port = BASE_PORT + alphabetical-index
_check-ip:
	@if [ -z "$(_ON_IP)" ]; then \
	  echo "ERROR: could not auto-detect Oracle-Node IP."; \
	  echo "       Run with: make run-vn-a ON_IP=<your_ip>"; \
	  exit 1; \
	fi
	@echo "Using Oracle-Node IP: $(_ON_IP)"

run-vn-a: build _check-ip
	$(VN_BIN) $(_ON_IP) $(shell expr $(BASE_PORT) + 0)

run-vn-b: build _check-ip
	$(VN_BIN) $(_ON_IP) $(shell expr $(BASE_PORT) + 1)

run-vn-c: build _check-ip
	$(VN_BIN) $(_ON_IP) $(shell expr $(BASE_PORT) + 2)

run-vn-d: build _check-ip
	$(VN_BIN) $(_ON_IP) $(shell expr $(BASE_PORT) + 3)

run-vn-e: build _check-ip
	$(VN_BIN) $(_ON_IP) $(shell expr $(BASE_PORT) + 4)

# ── clean ────────────────────────────────────────────────────
clean:
	rm -f $(VN_BIN)

# ── help ─────────────────────────────────────────────────────
help:
	@echo ""
	@echo "  make build          — compile virtual_node binary"
	@echo "  make run-on         — start Oracle Node  (default config)"
	@echo "  make run-on CONFIG=configs/ring.txt       — custom config"
	@echo "  make run-vn-a       — launch VN-A  (UDP port \$$(BASE_PORT)+0)"
	@echo "  make run-vn-b/c/d/e — launch VN-B/C/D/E"
	@echo "  make clean          — remove built binaries"
	@echo ""
	@echo "  Override variables:"
	@echo "    CONFIG=<path>     config file  (default: oracle-node-config.txt)"
	@echo "    ON_IP=<ip>        Oracle Node IP (auto-detected if omitted)"
	@echo "    BASE_PORT=<port>  UDP base port  (default: 6000)"
	@echo ""
