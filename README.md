# 8-Bit CPU Emulator

A custom 8-bit CPU emulator written in C, featuring a custom Instruction Set Architecture (ISA), 16 general-purpose registers, arithmetic and logical operations, memory management, stack operations, conditional branching, and subroutine support.

## Features

- **8-bit architecture** — 8-bit general-purpose registers and arithmetic.
- **16 general-purpose registers** — `a0` through `a15`.
- **Custom ISA** — A custom instruction set with immediate, register, memory, and control-flow instructions.
- **1 KB RAM** — 1024 bytes of addressable memory.
- **6 KB ROM** — 6144 bytes for program instructions.
- **256-byte stack** — Dedicated stack region with 8-bit and 16-bit push/pop operations.
- **CPU flags** — Zero, Carry, Negative, and Overflow flags.
- **Subroutine support** — `CALL` and `RET` instructions.
- **Execution limit** — Configurable maximum number of CPU cycles.
- **Binary execution** — Loads and executes programs from `.bin` files.

## Architecture

| Component | Description |
|---|---|
| Architecture | 8-bit |
| General-purpose registers | 16 |
| Register width | 8 bits |
| Program Counter (PC) | 16 bits |
| Stack Pointer (SP) | 16 bits |
| Flags register | 8 bits |
| ROM | 6144 bytes (6 KB) |
| RAM | 1024 bytes (1 KB) |
| Stack | 256 bytes |
| Instruction encoding | Variable length |

### Registers

The CPU contains 16 general-purpose registers:

`a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15`

Each register can store an unsigned 8-bit value (`0–255`).

Special-purpose registers:

| Register | Width | Description |
|---|---:|---|
| PC | 16-bit | Program Counter |
| SP | 16-bit | Stack Pointer |
| FLAGS | 8-bit | CPU status flags |

### Memory Layout

The CPU has separate ROM and RAM arrays.

**ROM**
- Size: 6144 bytes.
- Stores executable machine code.
- Instructions are fetched sequentially using the Program Counter.

**RAM**
- Size: 1024 bytes.
- Addresses `0–767` are available for general-purpose memory operations.
- Addresses `768–1023` are reserved for the stack.

**Stack**
- Size: 256 bytes.
- Grows downward from address `1023`.
- Uses `SP` to track the current stack position.

## CPU Flags

The CPU implements four status flags:

| Flag | Bit | Description |
|---|---:|---|
| Z | 0 | Zero — result is zero. |
| C | 1 | Carry — arithmetic carry or borrow status. |
| N | 2 | Negative — most significant bit is set. |
| V | 3 | Overflow — signed arithmetic overflow. |

The flags are stored in the `flags` register.

## Instruction Set Architecture (ISA)

The CPU uses a custom variable-length instruction encoding.

Instructions can operate on immediate values, registers, memory addresses, or the program counter.

### 1. Control Instructions

| Instruction | Opcode | Description |
|---|---:|---|
| `NOP` | `0x00` | Does nothing. |
| `HLT` | `0x01` | Halts CPU execution. |

### 2. Immediate Instructions

These instructions operate on a register and an 8-bit immediate value.

| Instruction | Opcode | Operation |
|---|---:|---|
| `MOVI` | `0x10` | `REGX = IMM` |
| `ADDI` | `0x11` | `REGX += IMM` |
| `SUBI` | `0x12` | `REGX -= IMM` |
| `MULI` | `0x13` | `REGX *= IMM` |
| `ANDI` | `0x14` | `REGX &= IMM` |
| `SHLI` | `0x15` | `REGX <<= IMM` |
| `SHRI` | `0x16` | `REGX >>= IMM` |
| `ORI` | `0x17` | `REGX |= IMM` |
| `XORI` | `0x18` | `REGX ^= IMM` |

### 3. Register Instructions

These instructions operate on two general-purpose registers.

| Instruction | Opcode | Operation |
|---|---:|---|
| `MOVR` | `0x20` | `REGX = REGY` |
| `ADDR` | `0x21` | `REGX += REGY` |
| `SUBR` | `0x22` | `REGX -= REGY` |
| `MULR` | `0x23` | `REGX *= REGY` |
| `ANDR` | `0x24` | `REGX &= REGY` |
| `SHLR` | `0x25` | `REGX <<= REGY` |
| `SHRR` | `0x26` | `REGX >>= REGY` |
| `ORR` | `0x27` | `REGX |= REGY` |
| `XORR` | `0x28` | `REGX ^= REGY` |
| `NOTR` | `0x29` | `REGX = ~REGX` |

### 4. Increment / Decrement

| Instruction | Opcode | Operation |
|---|---:|---|
| `INC` | `0x30` | `REGX++` |
| `DEC` | `0x31` | `REGX--` |

### 5. Memory Instructions

| Instruction | Opcode | Operation |
|---|---:|---|
| `STR` | `0xA1` | `MEM[ADDR] = REGX` |
| `STI` | `0xA2` | `MEM[ADDR] = IMM` |
| `LOAD` | `0xA3` | `REGX = MEM[ADDR]` |

General-purpose memory instructions cannot access the reserved stack region.

### 6. Comparison Instructions

| Instruction | Opcode | Operation |
|---|---:|---|
| `CMPI` | `0xB1` | Compare `REGX` with `IMM`. |
| `CMPR` | `0xB2` | Compare `REGX` with `REGY`. |

Comparison instructions update the CPU flags without modifying the source registers.

### 7. Jump Instructions

| Instruction | Opcode | Condition |
|---|---:|---|
| `JMP` | `0xC1` | Always jump. |
| `JZ` | `0xC2` | Zero flag is set. |
| `JNZ` | `0xC3` | Zero flag is clear. |
| `JC` | `0xC4` | Carry flag is set. |
| `JNC` | `0xC5` | Carry flag is clear. |
| `JN` | `0xC6` | Negative flag is set. |
| `JNN` | `0xC7` | Negative flag is clear. |
| `JV` | `0xC8` | Overflow flag is set. |
| `JNV` | `0xC9` | Overflow flag is clear. |

Jump instructions use 16-bit absolute ROM addresses.

### 8. Stack Instructions

| Instruction | Opcode | Operation |
|---|---:|---|
| `PUSHR` | `0xF1` | Push register value. |
| `PUSHI` | `0xF2` | Push immediate value. |
| `POP` | `0xF3` | Pop value into register. |
| `CALL` | `0xF4` | Push return address and jump. |
| `RET` | `0xF5` | Restore return address. |

`CALL` and `RET` use 16-bit return addresses.

## Instruction Encoding

Instructions have variable lengths depending on their operands.

The following table describes the encoding formats:

| Format | Layout | Size |
|---|---|---:|
| Single-byte | `OPCODE` | 1 byte |
| Immediate | `OPCODE REG IMM` | 3 bytes |
| Register | `OPCODE REGX REGY` | 3 bytes |
| Single register | `OPCODE REG` | 2 bytes |
| Memory store | `OPCODE ADDR_H ADDR_L REG` | 4 bytes |
| Immediate store | `OPCODE ADDR_H ADDR_L IMM` | 4 bytes |
| Memory load | `OPCODE REG ADDR_H ADDR_L` | 4 bytes |
| Address | `OPCODE ADDR_H ADDR_L` | 3 bytes |
| Immediate push | `OPCODE IMM` | 2 bytes |

**Important:** 16-bit addresses are encoded in big-endian order:

`ADDR_H` → High byte  
`ADDR_L` → Low byte

## Building

The emulator is written in standard C and uses the standard C library.

Compile using GCC:

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic cpu.c -o cpu
```

## Usage

Run the emulator with a binary program and a maximum cycle count:

```bash
./cpu program.bin 1000
```

Arguments:

| Argument | Description |
|---|---|
| `program.bin` | Binary machine code to execute. |
| `1000` | Maximum number of instructions to execute. |

The emulator loads the binary into ROM, initializes the CPU, and begins execution.

During execution, the CPU prints its register values, flags, PC, and SP.

## Example Program

The following example demonstrates a simple addition operation.

**Assembly-like representation:**

```asm
MOVI a0, 10
MOVI a1, 20
ADDR a0, a1
HLT
```

**Expected result:**

```text
a0 = 30
a1 = 20
```

The corresponding machine code is:

```text
10 00 0A
10 01 14
21 00 01
01
```

## Error Handling

The emulator includes basic runtime validation:

- Invalid opcodes.
- Invalid register indices.
- ROM out-of-bounds instruction fetching.
- Invalid memory addresses.
- Stack overflow.
- Stack underflow.
- Invalid jump addresses.
- Invalid return addresses.
- Binary files exceeding ROM capacity.

## Project Structure

```text
.
├── cpu.c
├── cpu
├── program.bin
└── README.md
```

## Project Goals

This project explores the fundamentals of CPU architecture and emulation through a custom-designed instruction set.

The main objectives are:

- Understanding instruction decoding and execution.
- Implementing arithmetic and logical operations.
- Managing registers and memory.
- Implementing stack-based operations.
- Understanding CPU status flags.
- Implementing branching and subroutine calls.
- Executing machine code through an instruction cycle.

## License

Choose and add a license before distributing or publishing this project.
# cpu-emulator
