# 2D parity with colour encoding
# R -> frame marker, G -> 1, B -> 0

ROWS= 5
COLS= 5
MAX_BITS= 20
PARITY_BITS= 11


def bits_to_colors(bits):
    return ''.join('G' if bit else 'B' for bit in bits)


def colors_to_bits(colors):
    return [1 if c =='G' else 0 for c in colors]


def make_grid(bits):
    # Parity is calculated using a 5x5 grid, so fill the rest with 0s
    padded =bits + [0]*(ROWS*COLS-len(bits))
    return [padded[i:i+COLS] for i in range(0,ROWS*COLS ,COLS)]


def get_parity(grid):
    row_parity =[]
    col_parity =[]

    for row in grid:
        p =0
        for bit in row:
            p ^=bit
        row_parity.append(p)

    for c in range(COLS):
        p=0
        for r in range(ROWS):
            p ^=grid[r][c]
        col_parity.append(p)

    corner=0
    for p in row_parity:
        corner^=p

    return row_parity, col_parity,corner


def encode(message):
    # if len(message) > MAX_BITS:
    #     print("Message is too long")
    #     return None

    bits=[int(x) for x in message]
    grid= make_grid(bits)

    row_p, col_p, corner_p = get_parity(grid)
    parity=row_p + col_p + [corner_p]

    msg_colors= bits_to_colors(bits)
    parity_colors= bits_to_colors(parity)
    encoded = "RRR"+msg_colors+"RRR"+parity_colors

    print("\nEncoding")
    print("Message:", message)
    print("Grid:")
    for i in range(ROWS):
        print(grid[i], " parity =",row_p[i])
    print("Column parity:",col_p)
    print("Corner parity:",corner_p)
    print("Encoded string:",encoded)

    return encoded


def decode(received):
    received=received.strip().upper()

    # Last 11 symbols are parity and the 3 before that are the ending RRR
    parity_start= len(received)-PARITY_BITS
    end_marker_start=parity_start-3

    if end_marker_start<3:
        print("Received string is too short")
        return None

    start_marker=received[:3]
    msg_colors =received[3:end_marker_start]
    end_marker =received[end_marker_start:parity_start]
    parity_colors =received[parity_start:]

    frame_error =start_marker!="RRR" or end_marker!="RRR"

    msg_bits=colors_to_bits(msg_colors)
    parity_bits=colors_to_bits(parity_colors)
    n=len(msg_bits)

    grid =make_grid(msg_bits)
    row_p, col_p,corner_p=get_parity(grid)

    received_rows=parity_bits[:ROWS]
    received_cols=parity_bits[ROWS:ROWS + COLS]
    received_corner=parity_bits[-1]

    bad_rows=[]
    bad_cols=[]

    for r in range(ROWS):
        if row_p[r]!=received_rows[r]:
            bad_rows.append(r)

    for c in range(COLS):
        if col_p[c]!=received_cols[c]:
            bad_cols.append(c)

    corner_error=corner_p!=received_corner

    print("\nDecoding")
    print("Received:",received)
    print("Message part:",msg_colors)

    if frame_error:
        print("Error in framing marker")

    elif len(bad_rows)==0 and len(bad_cols)==0 and not corner_error:
        print("No error detected")

    elif len(bad_rows)==1 and len(bad_cols)==1:
        r=bad_rows[0]
        c=bad_cols[0]
        index=r*COLS+c

        if index <n:
            print("Error found at bit", index)
            grid[r][c] ^=1
        else:
            print("Error is in the padded part, message bits are fine")

    elif len(bad_rows)==1 and len(bad_cols)==0:
        print("Error in row parity bit", bad_rows[0])

    elif len(bad_rows)==0 and len(bad_cols)==1:
        print("Error in column parity bit",bad_cols[0])

    elif len(bad_rows)==0 and len(bad_cols)==0 and corner_error:
        print("Error in corner parity bit")

    else:
        print("Unexpected error pattern")

    corrected_bits=[]
    for row in grid:
        corrected_bits.extend(row)

    result=''.join(str(bit) for bit in corrected_bits[:n])
    print("Corrected message:", result)

    return result


def main():
    while True:
        print("\n1. Encode")
        print("2. Decode")
        print("3. Quit")

        choice = input("Enter choice: ").strip()

        if choice == '1':
            msg = input("Enter binary message: ").strip()

            if not msg or not all(ch in '01' for ch in msg):
                print("Enter only 0s and 1s")
            elif len(msg) > MAX_BITS:
                print("Maximum message length is", MAX_BITS)
            else:
                encode(msg)

        elif choice == '2':
            received = input("Enter received colour string: ").strip().upper()

            if not received or not all(ch in 'RGB' for ch in received):
                print("Enter only R, G and B")
            else:
                decode(received)

        elif choice == '3':
            break

        else:
            print("Invalid choice")


if __name__ == "__main__":
    main()
