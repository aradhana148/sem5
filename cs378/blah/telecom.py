"""
Tele-Communication System: 2D Parity Error Detection/Correction with Color Encoding

Colors:
  R = Red  (framing marker only, not data)
  G = Green = 1
  B = Blue  = 0

Format: RRR + message_colors + RRR + parity_colors
  - message_colors: only the actual message bits (no padding sent)
  - parity is computed on a 5x5 grid (message padded with 0s to 25 bits)
  - parity is always 11 bits (5 row + 5 col + 1 corner)

Decoding trick: since parity is ALWAYS 11 bits, parse from the end:
  - Last 11 chars = parity
  - 3 chars before that = second RRR marker
  - 3 chars at start = first RRR marker
  - Everything in between = actual message
"""

GRID_ROWS = 5
GRID_COLS = 5
GRID_SIZE = GRID_ROWS * GRID_COLS  # 25
MAX_MSG_BITS = 20
PARITY_COUNT = GRID_ROWS + GRID_COLS + 1  # 11
MARKER_LEN = 3


def bits_to_colors(bits):
    """Convert a list of 0/1 to color string (G=1, B=0)."""
    return ''.join('G' if b == 1 else 'B' for b in bits)


def color_to_bit(c):
    """Convert a single color char to bit. G=1, anything else=0."""
    return 1 if c == 'G' else 0


def colors_to_bits(colors):
    """Convert a color string (G/B) to list of 0/1."""
    return [color_to_bit(c) for c in colors]


def pad_to_grid(bits):
    """Pad a list of bits with 0s to fill the 5x5 grid."""
    return bits + [0] * (GRID_SIZE - len(bits))


def build_grid(bits_25):
    """Build a 5x5 grid from a list of 25 bits."""
    grid = []
    for r in range(GRID_ROWS):
        grid.append(bits_25[r * GRID_COLS : (r + 1) * GRID_COLS])
    return grid


def compute_2d_parity(grid):
    """
    Compute even parity for each row, each column, and a corner parity.
    Returns (row_parities, col_parities, corner_parity).
    """
    row_parities = []
    for r in range(GRID_ROWS):
        p = 0
        for c in range(GRID_COLS):
            p ^= grid[r][c]
        row_parities.append(p)

    col_parities = []
    for c in range(GRID_COLS):
        p = 0
        for r in range(GRID_ROWS):
            p ^= grid[r][c]
        col_parities.append(p)

    corner_parity = 0
    for p in row_parities:
        corner_parity ^= p

    return row_parities, col_parities, corner_parity


def encode(message_bits):
    """
    Encode a binary message string into color-coded format with 2D parity.

    Only the actual message bits are sent (no padding).
    Parity is computed on the 5x5 grid (message padded with 0s).

    Format: RRR + message_colors + RRR + parity_colors (11)
    """
    bits = [int(b) for b in message_bits]
    n = len(bits)

    if n > MAX_MSG_BITS:
        print(f"ERROR: Message too long! Max {MAX_MSG_BITS} bits, got {n}.")
        return None

    # Pad to 25 for parity calculation
    padded = pad_to_grid(bits)
    grid = build_grid(padded)

    # Compute parity on the full 5x5 grid
    row_p, col_p, corner_p = compute_2d_parity(grid)
    parity_bits = row_p + col_p + [corner_p]

    # Build encoded string: only send actual message bits (not padded)
    message_colors = bits_to_colors(bits)
    parity_colors = bits_to_colors(parity_bits)

    encoded = f"RRR{message_colors}RRR{parity_colors}"

    print(f"\n--- ENCODING ---")
    print(f"Original message:  {message_bits} ({n} bits)")
    print(f"Grid (5x5, padded with 0s for parity):")
    for r in range(GRID_ROWS):
        print(f"  Row {r}: {grid[r]}  | row parity = {row_p[r]}")
    print(f"  Col parities: {col_p}")
    print(f"  Corner parity: {corner_p}")
    print(f"\nParity bits ({PARITY_COUNT}): {''.join(str(b) for b in parity_bits)}")
    print(f"Encoded (colors):  {encoded}")
    print(f"Total symbols:     {len(encoded)} (= 3 + {n} + 3 + {PARITY_COUNT})")

    return encoded


def decode(received_colors):
    """
    Decode a received color string and detect/correct at most 1 error.

    Format: RRR + message_colors + RRR + parity_colors (11)

    Since parity is ALWAYS 11 bits, we parse from the end:
      - Last 11 chars  = parity bits
      - 3 chars before = second RRR marker
      - First 3 chars  = first RRR marker
      - Middle         = actual message bits

    The message is padded with 0s to 25 for the 5x5 grid parity check.
    At most 1 bit may be corrupted anywhere.

    Returns:
        corrected message as string of 0s and 1s
    """
    received = received_colors.strip().upper()
    total = len(received)

    # Parse from the end (parity is always 11)
    parity_start = total - PARITY_COUNT
    marker2_start = parity_start - MARKER_LEN
    msg_start = MARKER_LEN
    msg_end = marker2_start

    if msg_end < msg_start:
        print("ERROR: String too short to contain message!")
        return None

    start_marker = received[0:MARKER_LEN]
    message_colors = received[msg_start:msg_end]
    end_marker = received[marker2_start:parity_start]
    parity_colors = received[parity_start:]

    # Check framing markers
    start_r_count = sum(1 for c in start_marker if c == 'R')
    end_r_count = sum(1 for c in end_marker if c == 'R')
    error_in_framing = (start_r_count < 3) or (end_r_count < 3)

    # Convert to bits
    msg_bits = colors_to_bits(message_colors)
    parity_bits = colors_to_bits(parity_colors)
    n = len(msg_bits)  # actual message length

    # Pad message to 25 for the 5x5 grid (same as encoder)
    padded = pad_to_grid(msg_bits)
    grid = build_grid(padded)

    # Extract received parities
    recv_row_p = parity_bits[:GRID_ROWS]
    recv_col_p = parity_bits[GRID_ROWS:GRID_ROWS + GRID_COLS]
    recv_corner_p = parity_bits[GRID_ROWS + GRID_COLS] if len(parity_bits) > GRID_ROWS + GRID_COLS else 0

    # Recompute parities from received data
    calc_row_p, calc_col_p, calc_corner_p = compute_2d_parity(grid)

    print(f"\n--- DECODING ---")
    print(f"Received:          {received_colors}")
    print(f"Start marker:      {start_marker} ({'OK' if start_r_count == 3 else 'CORRUPTED'})")
    print(f"Message colors:    {message_colors} ({n} bits)")
    print(f"End marker:        {end_marker} ({'OK' if end_r_count == 3 else 'CORRUPTED'})")
    print(f"Parity colors:     {parity_colors}")
    print(f"\nGrid (5x5, message padded with 0s):")
    for r in range(GRID_ROWS):
        print(f"  Row {r}: {grid[r]}")

    print(f"\nReceived  row parities: {recv_row_p}")
    print(f"Computed  row parities: {calc_row_p}")
    print(f"Received  col parities: {recv_col_p}")
    print(f"Computed  col parities: {calc_col_p}")
    print(f"Received  corner parity: {recv_corner_p}")
    print(f"Computed  corner parity: {calc_corner_p}")

    # Find mismatching rows and columns
    bad_rows = [r for r in range(GRID_ROWS) if calc_row_p[r] != recv_row_p[r]]
    bad_cols = [c for c in range(GRID_COLS) if calc_col_p[c] != recv_col_p[c]]
    corner_mismatch = (calc_corner_p != recv_corner_p)

    if error_in_framing:
        print(f"\n⚠️  Error in FRAMING marker (one R was corrupted)")
        print(f"   Data and parity are intact — no correction needed.")
    elif len(bad_rows) == 0 and len(bad_cols) == 0 and not corner_mismatch:
        print(f"\n✅ No errors detected!")
    elif len(bad_rows) == 1 and len(bad_cols) == 1:
        err_r = bad_rows[0]
        err_c = bad_cols[0]
        flat_idx = err_r * GRID_COLS + err_c
        if flat_idx < n:
            print(f"\n⚠️  Error at data bit: row {err_r}, col {err_c} (bit index {flat_idx})")
            print(f"   Flipping bit from {grid[err_r][err_c]} to {1 - grid[err_r][err_c]}")
            grid[err_r][err_c] ^= 1
        else:
            # Error is in the padding area — padding was supposed to be 0
            # This means the error was actually elsewhere (shouldn't happen with 1 error)
            print(f"\n⚠️  Error detected in padding area: row {err_r}, col {err_c}")
            print(f"   This is in the 0-padded region — data is fine.")
    elif len(bad_rows) == 1 and len(bad_cols) == 0:
        print(f"\n⚠️  Error in ROW PARITY bit for row {bad_rows[0]}")
        print(f"   (Parity bit corrupted, data is fine)")
    elif len(bad_rows) == 0 and len(bad_cols) == 1:
        print(f"\n⚠️  Error in COLUMN PARITY bit for col {bad_cols[0]}")
        print(f"   (Parity bit corrupted, data is fine)")
    elif len(bad_rows) == 0 and len(bad_cols) == 0 and corner_mismatch:
        print(f"\n⚠️  Error in CORNER PARITY bit")
        print(f"   (Parity bit corrupted, data is fine)")
    else:
        print(f"\n❌ Unexpected error pattern!")
        print(f"   Bad rows: {bad_rows}, Bad cols: {bad_cols}")

    # Extract corrected message (only the actual bits, not padding)
    corrected = []
    for r in range(GRID_ROWS):
        corrected.extend(grid[r])
    result = ''.join(str(b) for b in corrected[:n])

    print(f"\nCorrected message: {result}")

    return result


def main():
    print("=" * 60)
    print("  2D Parity Error Detection/Correction (Color Encoding)")
    print(f"  5x5 grid parity | Max {MAX_MSG_BITS} message bits")
    print("=" * 60)

    while True:
        print("\nChoose mode:")
        print("  1) Encode a binary message → color string")
        print("  2) Decode a received color string → corrected binary")
        print("  3) Quit")
        choice = input("\nEnter choice (1/2/3): ").strip()

        if choice == '1':
            msg = input(f"Enter binary message (max {MAX_MSG_BITS} bits): ").strip()
            if not all(c in '01' for c in msg):
                print("Invalid! Only 0s and 1s allowed.")
                continue
            if len(msg) > MAX_MSG_BITS:
                print(f"Too long! Max {MAX_MSG_BITS} bits.")
                continue
            encode(msg)

        elif choice == '2':
            received = input("Enter received color string: ").strip().upper()
            if not all(c in 'RGB' for c in received):
                print("Invalid! Only R, G, B characters allowed.")
                continue
            decode(received)

        elif choice == '3':
            print("Goodbye!")
            break
        else:
            print("Invalid choice.")


if __name__ == "__main__":
    main()

RRRGGBGBGGBGRRRGBBBBGBBBBG