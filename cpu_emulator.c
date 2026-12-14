#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h>
#include <errno.h>

#define MAX_REGISTERS 16
#define RAM_SIZE 1024
#define ROM_SIZE 6144

#define STACK_SIZE 256
#define STACK_TOP (RAM_SIZE - 1)
#define STACK_BOTTOM (RAM_SIZE - STACK_SIZE)

typedef struct {
    uint8_t regs[MAX_REGISTERS]; /* a0 - a15 */
    uint8_t flags; /* Z C N V */
    uint8_t rom[ROM_SIZE]; /* code is loaded here */
    uint8_t ram[RAM_SIZE]; /* cpu's memory */
    bool halted; /* true if the CPU is halted */
    uint16_t pc; /* program counter */
    uint16_t sp; /* stack pointer */
    uint64_t max_cycles; /* max operations the CPU will be able to execute */
} CPU;

#define FLAG_Z (0x01 << 0) /* ZERO */
#define FLAG_C (0x01 << 1) /* CARRY */
#define FLAG_N (0x01 << 2) /* NEGATIVE */
#define FLAG_V (0x01 << 3) /* OVERFLOW */

typedef enum
{
    a0  = 0x0,
    a1  = 0x1,
    a2  = 0x2,
    a3  = 0x3,
    a4  = 0x4,
    a5  = 0x5,
    a6  = 0x6,
    a7  = 0x7,
    a8  = 0x8,
    a9  = 0x9,
    a10 = 0xa,
    a11 = 0xb,
    a12 = 0xc,
    a13 = 0xd,
    a14 = 0xe,
    a15 = 0xf,
} Registers;

typedef enum /* uint8_t */
{
    NOP = 0x00, /* does nothing */
    HLT = 0x01, /* stops the cpu */

    MOVI = 0x10, /* REGX = IMM */
    ADDI = 0x11, /* REGX += IMM */
    SUBI = 0x12, /* REGX -= IMM */
    MULI = 0x13, /* REGX *= IMM */
    ANDI = 0x14, /* REGX &= IMM */
    SHLI = 0x15, /* REGX <<= IMM */
    SHRI = 0x16, /* REGX >>= IMM */
    ORI = 0x17, /* REGX |= IMM */
    XORI = 0x18, /* REGX ^= IMM */

    MOVR = 0x20, /* REGX = REGY */
    ADDR = 0x21, /* REGX += REGY */
    SUBR = 0x22, /* REGX -= REGY */
    MULR = 0x23, /* REGX *= REGY */ 
    ANDR = 0x24, /* REGX &= REGY */
    SHLR = 0x25, /* REGX <<= REGY */
    SHRR = 0x26, /* REGX >>= REGY */
    ORR = 0x27, /* REGX |= REGY */
    XORR = 0x28, /* REGX ^= REGY */
    NOTR = 0x29, /* REGX = ~REGX */

    INC = 0x30, /* REGX++ */
    DEC = 0x31, /* REGX-- */

    STR = 0xa1, /* mem[ADDR] = REGX */
    STI = 0xa2, /* mem[ADDR] = IMM */
    LOAD = 0xa3, /* REGX = mem[ADDR] */

    CMPI = 0xb1, /* CMP(REGX,IMM) */
    CMPR = 0xb2, /* CMP(REGX,REGY) */

    JMP = 0xc1, /* PC = ADDR */
    JZ = 0xc2, /* IF(ZERO) PC = ADDR */
    JNZ = 0xc3, /* IF(!ZERO) PC = ADDR */
    JC = 0xc4, /* IF(CARRY) PC = ADDR */
    JNC = 0xc5, /* IF(!CARRY) PC = ADDR */
    JN = 0xc6, /* IF(NEGATIVE) PC = ADDR */
    JNN = 0xc7, /* IF(!NEGATIVE) PC = ADDR */
    JV = 0xc8, /* IF(OVERFLOW) PC = ADDR */
    JNV = 0xc9, /* IF(!OVERFLOW) PC = ADDR */

    PUSHR = 0xf1, /* PUSH(REGX) */
    PUSHI = 0xf2, /* PUSH(IMM) */
    POP = 0xf3, /* POP(REGX) */
    CALL = 0xf4, /* PUSH(PC), PC = ADDR */
    RET = 0xf5, /* POP(PC) */
} ISA;

bool fetch8(CPU *cpu, uint8_t *out) {
    if(cpu->pc >= ROM_SIZE) {
        printf("error from fetch8: function failed to read BYTE, (pc out of bounds: %d AVAILABLE{%d - %d})\n",cpu->pc,0,ROM_SIZE-1);
        return 0;
    }

    *out = cpu->rom[cpu->pc++];
    return 1;
}

bool fetch16(CPU *cpu, uint16_t *out) {
    if(cpu->pc >= ROM_SIZE-1) {
        printf("error from fetch16: function failed to read WORD, (pc out of bounds: %d AVAILABLE{%d - %d})\n",cpu->pc,0,ROM_SIZE-1);
        return false;
    }

    uint8_t high = cpu->rom[cpu->pc++];
    uint8_t low = cpu->rom[cpu->pc++];

    *out = (uint16_t)low | ((uint16_t)high << 8);
    return true;
}

bool push8(CPU *cpu, uint8_t value) {
    if(cpu->sp < STACK_BOTTOM) {
        printf("error from push8: function failed to push BYTE(%d), (sp out of bounds: %d AVAILABLE{%d - %d})",value,cpu->sp,STACK_BOTTOM,STACK_TOP);
        return false;
    }

    cpu->ram[cpu->sp--] = value;
    return true;
}

bool push16(CPU *cpu, uint16_t value) {
    if(cpu->sp < STACK_BOTTOM+1) {
        printf("error from push16: function failed to push WORD(%d), (sp out of bounds: %d AVAILABLE{%d - %d})",value,cpu->sp,STACK_BOTTOM+1,STACK_TOP);
        return false;
    }

    uint8_t high = (uint8_t)(value >> 8) & 0xff;
    uint8_t low = (uint8_t)(value & 0xff);

    if(!push8(cpu,low)) return 0;
    if(!push8(cpu,high)) return 0;

    return true;
}

bool pop8(CPU *cpu, uint8_t *out) {
    if(cpu->sp >= STACK_TOP) {
        printf("error from pop8: function failed to pop BYTE, (sp out of bounds: %d AVAILABLE{%d - %d})",cpu->sp,STACK_BOTTOM-1,STACK_TOP-1);
        return false;
    }

    *out = cpu->ram[++cpu->sp];
    return true;
}

bool pop16(CPU *cpu, uint16_t *out) {
    if(cpu->sp >= STACK_TOP-1) {
        printf("error from pop16: function failed to pop WORD, (sp out of bounds: %d AVAILABLE{%d - %d})",cpu->sp,STACK_BOTTOM-1,STACK_TOP-2);
        return false;
    }

    uint8_t high;
    if(!pop8(cpu,&high)) return 0;
    uint8_t low;
    if(!pop8(cpu,&low)) return 0;

    *out = ((uint16_t)high << 8) | (uint16_t)low;
    return true;
}

bool mem_write8(CPU *cpu, uint16_t addr, uint8_t value) {
    if(addr >= STACK_BOTTOM) {
        printf("error from mem_write8: function failed to write BYTE(%d) in ADDR(%d) AVAILABLE{%d - %d}\n",value,addr,0,STACK_BOTTOM-1);
        return false;
    }

    cpu->ram[addr] = value;
    return true;
}

bool mem_read8(CPU *cpu, uint16_t addr, uint8_t *out) {
    if(addr >= STACK_BOTTOM) {
        printf("error from mem_read8: function failed to read BYTE in ADDR(%d) AVAILABLE{%d - %d}\n",addr,0,STACK_BOTTOM-1);
        return false;
    }

    *out = cpu->ram[addr];
    return true;
}

typedef struct {
    ISA opcode; /* uint8_t */
    uint8_t rdx;
    uint8_t rdy;
    uint8_t imm;
    uint16_t addr;
} Instruction;

bool isvalid_reg(uint8_t reg) {
    if(reg >= a0 && reg <= a15) return 1;
    printf("error from instruction_decode: function fetched an invalid register(%d) AVAILABLE{%d - %d}\n",reg,a0,a15);
    return 0;
}

bool instruction_decode(CPU *cpu, Instruction *out) {
    uint8_t opcode;
    if(!fetch8(cpu,&opcode)) return 0;

    switch(opcode) {
        case NOP:
        case HLT:
        case RET:
            *out = (Instruction){opcode};
            break;

        case MOVI:
        case ADDI:
        case SUBI:
        case MULI:
        case ANDI:
        case ORI:
        case XORI:
        case SHLI:
        case SHRI:
        case CMPI: {
            uint8_t rdx;
            uint8_t imm;
            if(!fetch8(cpu,&rdx)) return 0;
            if(!fetch8(cpu,&imm)) return 0;
            if(!isvalid_reg(rdx)) return 0;

            *out = (Instruction){.opcode=opcode,.rdx=rdx,.imm=imm};
            break;
        }

        case MOVR:
        case ADDR:
        case SUBR:
        case MULR:
        case ANDR:
        case ORR:
        case XORR:
        case SHLR:
        case SHRR:
        case CMPR: {
            uint8_t rdx;
            uint8_t rdy;
            if(!fetch8(cpu,&rdx)) return 0;
            if(!fetch8(cpu,&rdy)) return 0;
            if(!isvalid_reg(rdx) || !isvalid_reg(rdy)) return 0;

            *out = (Instruction){.opcode=opcode,.rdx=rdx,.rdy=rdy};
            break;
        }

        case INC:
        case DEC:
        case PUSHR:
        case POP:
        case NOTR: {
            uint8_t rdx;
            if(!fetch8(cpu,&rdx)) return 0;
            if(!isvalid_reg(rdx)) return 0;

            *out = (Instruction){.opcode=opcode,.rdx=rdx};
            break;
        }

        case STI: {
            uint16_t addr;
            uint8_t imm;
            if(!fetch16(cpu,&addr)) return 0;
            if(!fetch8(cpu,&imm)) return 0;

            *out = (Instruction){.opcode=opcode,.imm=imm,.addr=addr};
            break;
        }

        case STR: {
            uint16_t addr;
            uint8_t rdx;
            if(!fetch16(cpu,&addr)) return 0;
            if(!fetch8(cpu,&rdx)) return 0;
            if(!isvalid_reg(rdx)) return 0;

            *out = (Instruction){.opcode=opcode,.rdx=rdx,.addr=addr};
            break;
        }

        case LOAD: {
            uint8_t rdx;
            uint16_t addr;
            if(!fetch8(cpu,&rdx)) return 0;
            if(!fetch16(cpu,&addr)) return 0;
            if(!isvalid_reg(rdx)) return 0;

            *out = (Instruction){.opcode=opcode,.rdx=rdx,.addr=addr};
            break;
        }

        case PUSHI: {
            uint8_t imm;
            if(!fetch8(cpu,&imm)) return 0;

            *out = (Instruction){.opcode=opcode,.imm=imm};
            break;
        }

        case JMP:
        case JC:
        case JNC:
        case JZ:
        case JNZ:
        case JN:
        case JNN:
        case JV:
        case JNV:
        case CALL: {
            uint16_t addr;
            if(!fetch16(cpu,&addr)) return 0;

            *out = (Instruction){.opcode=opcode,.addr=addr};
            break;
        }

        default:
            printf("error from instruction_decode: function read an invalid opcode(%d) AVAILABLE{%d - %d}",opcode,NOP,RET);
            return 0;
    }

    return 1;
}

CPU cpu_init(uint64_t max_cycles) {
    CPU new_cpu = {0};
    new_cpu.sp = STACK_TOP;
    new_cpu.max_cycles = max_cycles;
    return new_cpu;
}

bool cpu_step(CPU *cpu) {
    if(cpu->halted) return true;

    Instruction ins;
    if(!instruction_decode(cpu,&ins)) return false;

    switch(ins.opcode) {
        case NOP: break;
        case HLT:
            cpu->halted = true; 
            break;

        case MOVI:
            cpu->regs[ins.rdx] = ins.imm;
            break;
        case ADDI: {
            uint16_t result = cpu->regs[ins.rdx] + ins.imm;
            uint8_t value = (uint8_t)result;

            if(result > 0xff) cpu->flags |= FLAG_C;
            else cpu->flags &= ~FLAG_C;

            if((~(cpu->regs[ins.rdx] ^ ins.imm) & (cpu->regs[ins.rdx] ^ value)) & 0x80) cpu->flags |= FLAG_V;
            else cpu->flags &= ~FLAG_V;

            if(value == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(value & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            cpu->regs[ins.rdx] = value;
            break;
        }
        case SUBI: {
            uint8_t result = cpu->regs[ins.rdx] - ins.imm;

            if(cpu->regs[ins.rdx] >= ins.imm) cpu->flags |= FLAG_C;
            else cpu->flags &= ~FLAG_C;

            if((cpu->regs[ins.rdx] ^ ins.imm) & (cpu->regs[ins.rdx] ^ result) & 0x80) cpu->flags |= FLAG_V;
            else cpu->flags &= ~FLAG_V;

            if(result == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(result & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            cpu->regs[ins.rdx] = result;
            break;
        }
        case MULI: {
            uint16_t result = cpu->regs[ins.rdx] * ins.imm;
            uint8_t value = (uint8_t)result;

            if(result > 0xff) cpu->flags |= FLAG_C;
            else cpu->flags &= ~FLAG_C;

            if(value == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(value & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            cpu->flags &= ~FLAG_V;
            cpu->regs[ins.rdx] = value;
            break;
        }
        case ANDI: {
            uint8_t result = cpu->regs[ins.rdx] & ins.imm;

            if(result == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(result & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            cpu->flags &= ~(FLAG_C | FLAG_V);
            cpu->regs[ins.rdx] = result;
            break;
        }
        case ORI: {
            uint8_t result = cpu->regs[ins.rdx] | ins.imm;

            if(result == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(result & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            cpu->flags &= ~(FLAG_C | FLAG_V);
            cpu->regs[ins.rdx] = result;
            break;
        }
        case XORI: {
            uint8_t result = cpu->regs[ins.rdx] ^ ins.imm;

            if(result == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(result & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            cpu->flags &= ~(FLAG_C | FLAG_V);
            cpu->regs[ins.rdx] = result;
            break;
        }
        case SHRI: {
            uint8_t result = cpu->regs[ins.rdx];
            if(ins.imm >= 8) {
                result = 0;
                cpu->flags &= ~FLAG_C;
            } else if(ins.imm > 0) {
                if((cpu->regs[ins.rdx] >> (ins.imm - 1)) & 1) cpu->flags |= FLAG_C;
                else cpu->flags &= ~FLAG_C;

                result = cpu->regs[ins.rdx] >> ins.imm;
            }

            if(result == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(result & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            cpu->flags &= ~FLAG_V;
            cpu->regs[ins.rdx] = result;

            break;
        }
        case SHLI: {
           uint8_t result = cpu->regs[ins.rdx];
            if(ins.imm >= 8) {
                result = 0;
                cpu->flags &= ~FLAG_C;
            } else if(ins.imm > 0) {
                if((cpu->regs[ins.rdx] >> (8 - ins.imm)) & 1) cpu->flags |= FLAG_C;
                else cpu->flags &= ~FLAG_C;

                result = cpu->regs[ins.rdx] << ins.imm;
            }

            if(result == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(result & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            cpu->flags &= ~FLAG_V;
            cpu->regs[ins.rdx] = result;

            break;
        }
        
        case MOVR:
            cpu->regs[ins.rdx] = cpu->regs[ins.rdy];
            break;
        case ADDR: {
            uint16_t result = cpu->regs[ins.rdx] + cpu->regs[ins.rdy];
            uint8_t value = (uint8_t)result;

            if(result > 0xff) cpu->flags |= FLAG_C;
            else cpu->flags &= ~FLAG_C;

            if((~(cpu->regs[ins.rdx] ^ cpu->regs[ins.rdy]) & (cpu->regs[ins.rdx] ^ value)) & 0x80) cpu->flags |= FLAG_V;
            else cpu->flags &= ~FLAG_V;

            if(value == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(value & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            cpu->regs[ins.rdx] = value;
            break;
        }
        case SUBR: {
            uint8_t result = cpu->regs[ins.rdx] - cpu->regs[ins.rdy];

            if(cpu->regs[ins.rdx] >= cpu->regs[ins.rdy]) cpu->flags |= FLAG_C;
            else cpu->flags &= ~FLAG_C;

            if(((cpu->regs[ins.rdx] ^ cpu->regs[ins.rdy]) & (cpu->regs[ins.rdx] ^ result)) & 0x80) cpu->flags |= FLAG_V;
            else cpu->flags &= ~FLAG_V;

            if(result == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(result & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            cpu->regs[ins.rdx] = result;
            break;
        }
        case MULR: {
            uint16_t result = cpu->regs[ins.rdx] * cpu->regs[ins.rdy];
            uint8_t value = (uint8_t)result;

            if(result > 0xff) cpu->flags |= FLAG_C;
            else cpu->flags &= ~FLAG_C;

            if(value == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(value & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            cpu->flags &= ~FLAG_V;
            cpu->regs[ins.rdx] = value;
            break;
        }
        case ANDR: {
            uint8_t result = cpu->regs[ins.rdx] & cpu->regs[ins.rdy];

            if(result == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(result & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            cpu->flags &= ~(FLAG_C | FLAG_V);
            cpu->regs[ins.rdx] = result;
            break;
        }
        case XORR: {
            uint8_t result = cpu->regs[ins.rdx] ^ cpu->regs[ins.rdy];

            if(result == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(result & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            cpu->flags &= ~(FLAG_C | FLAG_V);
            cpu->regs[ins.rdx] = result;
            break;
        }
        case ORR: {
            uint8_t result = cpu->regs[ins.rdx] | cpu->regs[ins.rdy];

            if(result == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(result & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            cpu->flags &= ~(FLAG_C | FLAG_V);
            cpu->regs[ins.rdx] = result;
            break;
        }
        case SHRR: {
            uint8_t result = cpu->regs[ins.rdx];
            if(cpu->regs[ins.rdy] >= 8) {
                result = 0;
                cpu->flags &= ~FLAG_C;
            } else if(cpu->regs[ins.rdy] > 0) {
                if((cpu->regs[ins.rdx] >> (cpu->regs[ins.rdy] - 1)) & 1) cpu->flags |= FLAG_C;
                else cpu->flags &= ~FLAG_C;

                result = cpu->regs[ins.rdx] >> cpu->regs[ins.rdy];
            }

            if(result == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(result & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            cpu->flags &= ~FLAG_V;
            cpu->regs[ins.rdx] = result;

            break;
        }
        case SHLR: {
            uint8_t result = cpu->regs[ins.rdx];
            if(cpu->regs[ins.rdy] >= 8) {
                result = 0;
                cpu->flags &= ~FLAG_C;
            } else if(cpu->regs[ins.rdy] > 0) {
                if((cpu->regs[ins.rdx] >> (8 - cpu->regs[ins.rdy])) & 1) cpu->flags |= FLAG_C;
                else cpu->flags &= ~FLAG_C;

                result = cpu->regs[ins.rdx] << cpu->regs[ins.rdy];
            }

            if(result == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(result & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            cpu->flags &= ~FLAG_V;
            cpu->regs[ins.rdx] = result;

            break;
        }
        case NOTR: {
            uint8_t result = ~cpu->regs[ins.rdx];

            if(result == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(result & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            cpu->flags &= ~(FLAG_C | FLAG_V);
            cpu->regs[ins.rdx] = result;
            break;
        }

        case INC: {
            uint8_t result = cpu->regs[ins.rdx] + 1;

            if(result == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(result & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            if(cpu->regs[ins.rdx] == 0x7f) cpu->flags |= FLAG_V;
            else cpu->flags &= ~FLAG_V;

            cpu->regs[ins.rdx] = result;
            break;
        }
        case DEC: {
            uint8_t result = cpu->regs[ins.rdx] - 1;

            if(result == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(result & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            if(cpu->regs[ins.rdx] == 0x80) cpu->flags |= FLAG_V;
            else cpu->flags &= ~FLAG_V;

            cpu->regs[ins.rdx] = result;
            break;
        }

        case STI:
            if(!mem_write8(cpu,ins.addr,ins.imm)) return false;
            break;
        case STR:
            if(!mem_write8(cpu,ins.addr,cpu->regs[ins.rdx])) return false;
            break;
        case LOAD: {
            uint8_t value;
            if(!mem_read8(cpu,ins.addr,&value)) return false;
            cpu->regs[ins.rdx] = value;
            break;
        } 

        case CMPI: {
            uint8_t result = cpu->regs[ins.rdx] - ins.imm;

            if(cpu->regs[ins.rdx] >= ins.imm) cpu->flags |= FLAG_C;
            else cpu->flags &= ~FLAG_C;

            if((cpu->regs[ins.rdx] ^ ins.imm) & (cpu->regs[ins.rdx] ^ result) & 0x80) cpu->flags |= FLAG_V;
            else cpu->flags &= ~FLAG_V;

            if(result == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(result & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            break;
        }
        case CMPR: {
            uint8_t result = cpu->regs[ins.rdx] - cpu->regs[ins.rdy];

            if(cpu->regs[ins.rdx] >= cpu->regs[ins.rdy]) cpu->flags |= FLAG_C;
            else cpu->flags &= ~FLAG_C;

            if(((cpu->regs[ins.rdx] ^ cpu->regs[ins.rdy]) & (cpu->regs[ins.rdx] ^ result)) & 0x80) cpu->flags |= FLAG_V;
            else cpu->flags &= ~FLAG_V;

            if(result == 0) cpu->flags |= FLAG_Z;
            else cpu->flags &= ~FLAG_Z;

            if(result & 0x80) cpu->flags |= FLAG_N;
            else cpu->flags &= ~FLAG_N;

            break;
        }

        case JMP:
            if(ins.addr >= ROM_SIZE) {
                printf("error from cpu_step: function failed to execute opcode(JMP)\n");
                printf("reason: address out of bounds %d AVAILABLE{%d - %d}\n",ins.addr,0,ROM_SIZE-1);
                return false;
            }

            cpu->pc = ins.addr;
            break;
        case JZ:    
            if(ins.addr >= ROM_SIZE) {
                printf("error from cpu_step: function failed to execute opcode(JMP)\n");
                printf("reason: address out of bounds %d AVAILABLE{%d - %d}\n",ins.addr,0,ROM_SIZE-1);
                return false;
            }

            if(cpu->flags & FLAG_Z) cpu->pc = ins.addr;
            break;
        case JNZ:    
            if(ins.addr >= ROM_SIZE) {
                printf("error from cpu_step: function failed to execute opcode(JNZ)\n");
                printf("reason: address out of bounds %d AVAILABLE{%d - %d}\n",ins.addr,0,ROM_SIZE-1);
                return false;
            }

            if(!(cpu->flags & FLAG_Z)) cpu->pc = ins.addr;
            break;
        case JC:    
            if(ins.addr >= ROM_SIZE) {
                printf("error from cpu_step: function failed to execute opcode(JC)\n");
                printf("reason: address out of bounds %d AVAILABLE{%d - %d}\n",ins.addr,0,ROM_SIZE-1);
                return false;
            }

            if(cpu->flags & FLAG_C) cpu->pc = ins.addr;
            break;
        case JNC: 
            if(ins.addr >= ROM_SIZE) {
                printf("error from cpu_step: function failed to execute opcode(JNC)\n");
                printf("reason: address out of bounds %d AVAILABLE{%d - %d}\n",ins.addr,0,ROM_SIZE-1);
                return false;
            }

            if(!(cpu->flags & FLAG_C)) cpu->pc = ins.addr;
            break;
        case JV:
            if(ins.addr >= ROM_SIZE) {
                printf("error from cpu_step: function failed to execute opcode(JV)\n");
                printf("reason: address out of bounds %d AVAILABLE{%d - %d}\n",ins.addr,0,ROM_SIZE-1);
                return false;
            }

            if(cpu->flags & FLAG_V) cpu->pc = ins.addr;
            break;
        case JNV: 
            if(ins.addr >= ROM_SIZE) {
                printf("error from cpu_step: function failed to execute opcode(JNV)\n");
                printf("reason: address out of bounds %d AVAILABLE{%d - %d}\n",ins.addr,0,ROM_SIZE-1);
                return false;
            }

            if(!(cpu->flags & FLAG_V)) cpu->pc = ins.addr;
            break;
        case JN:
            if(ins.addr >= ROM_SIZE) {
                printf("error from cpu_step: function failed to execute opcode(JN)\n");
                printf("reason: address out of bounds %d AVAILABLE{%d - %d}\n",ins.addr,0,ROM_SIZE-1);
                return false;
            }

            if(cpu->flags & FLAG_N) cpu->pc = ins.addr;
            break;
        case JNN:
            if(ins.addr >= ROM_SIZE) {
                printf("error from cpu_step: function failed to execute opcode(JNN)\n");
                printf("reason: address out of bounds %d AVAILABLE{%d - %d}\n",ins.addr,0,ROM_SIZE-1);
                return false;
            }

            if(!(cpu->flags & FLAG_N)) cpu->pc = ins.addr;
            break;

        case PUSHI:
            if(!push8(cpu,ins.imm)) return false;
            break;
        case PUSHR:
            if(!push8(cpu,cpu->regs[ins.rdx])) return false;
            break;
        case POP: {
            uint8_t value;
            if(!pop8(cpu,&value)) return false;
            cpu->regs[ins.rdx] = value;
            break;
        }
        case CALL: 
            if(ins.addr >= ROM_SIZE) {
                printf("error from cpu_step: function failed to execute opcode(CALL)\n");
                printf("reason: address out of bounds %d AVAILABLE{%d - %d}\n",ins.addr,0,ROM_SIZE-1);
                return false;
            }

            if(!push16(cpu,cpu->pc)) return false;
            cpu->pc = ins.addr;
            break;
        case RET: {
            uint16_t pc;
            if(!pop16(cpu,&pc)) return false;

            if(pc >= ROM_SIZE) {
                printf("error from cpu_step: function failed to execute opcode(RET)\n");
                printf("reason: address out of bounds %d AVAILABLE{%d - %d}\n",pc,0,ROM_SIZE-1);
                return false;
            }

            cpu->pc = pc;
            break;
        }
        default: return false;
    }

    return true;
}

void cpu_dump(CPU cpu);
int cpu_execute(CPU *cpu) {
    uint64_t cycle_count = 0;
    while(!cpu->halted && cycle_count < cpu->max_cycles) {
        if(!cpu_step(cpu)) return false;
        cycle_count++;
        cpu_dump(*cpu);
    }

    return true;
}

int cpu_load(CPU *cpu, char *filename) {
    FILE *file = fopen(filename,"rb");
    if(!file) {
        printf("error from cpu_load: function failed to load binary code, (invalid file: %s)",filename);
        return false;
    }

    uint8_t byte;
    while(fread(&byte,1,1,file) == 1) {
        if(cpu->pc >= ROM_SIZE) {
            printf("error from cpu_load: binart file %s is TOO BIG, AVAILABLE{6KB}",filename);
            fclose(file);
            return false;
        }

        cpu->rom[cpu->pc++] = byte;
    }

    fclose(file);

    cpu->pc = 0;
    return true;
}

void cpu_dump(CPU cpu) {
    printf("\n==========8-BIT CPU==========\n");
    printf("Registers:\n");

    for(int i=a0; i<a15; i++) {
        printf("a%d = %d\n",i,cpu.regs[i]);
    }

    printf("Flags:\n");
    printf("Z: %s | C: %s | N: %s | V: %s\n",(cpu.flags & FLAG_Z) ? "ON" : "OFF",
                                             (cpu.flags & FLAG_C) ? "ON" : "OFF",
                                             (cpu.flags & FLAG_N) ? "ON" : "OFF",
                                             (cpu.flags & FLAG_V) ? "ON" : "OFF");
    printf("Extra registers:\n");
    printf("PC = %d | SP = %d\n\n",cpu.pc,cpu.sp);
}

int main(int argc, char **argv) {
    if(argc != 3) {
        printf("error from main: invalid ussage of arguments\n");
        printf("correct ussage: ./%s file.bin max_cycles\n",__FILE__);
        return 1;
    }

    if(argv[2][0] == '-') {
        printf("error from main: max_cycles cannot be a negative number\n");
        return 1;
    }

    char *endPtr;
    errno = 0;

    /* converting string to number */
    unsigned long long max_cycles = strtoull(argv[2],&endPtr,10);
    if(errno == ERANGE || endPtr == argv[2] || *endPtr != '\0') {
        printf("error from main: invalid max_cycles number: %s\n",argv[2]);
        return 1;
    }

    CPU cpu = cpu_init((uint64_t)max_cycles);
    if(!cpu_load(&cpu,argv[1])) return 1;
    if(!cpu_execute(&cpu)) return 1;

    return 0;
}
