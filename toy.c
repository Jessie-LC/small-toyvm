#include <stdio.h>
#include <stdint.h>
#include <malloc.h>
#include <string.h>
#include <time.h>

typedef struct ToyVM toyvm_t;

typedef void(*toyop_t)(toyvm_t* vm);

static constexpr uint8_t   RAM_SIZE = 0x20;
static constexpr uint8_t   OUT_SIZE = 0x20;
static constexpr uint8_t STACK_SIZE = 0x40;
static constexpr uint8_t   ROM_SIZE = 0x80;

static constexpr uint8_t   OUT_START = 0x1F;
static constexpr uint8_t STACK_START = 0x3F;
static constexpr uint8_t   ROM_START = 0x7F;

static constexpr uint8_t STATUS_NEGATIVE = 0b0001'0000;
static constexpr uint8_t     STATUS_ZERO = 0b0010'0000;
static constexpr uint8_t    STATUS_CARRY = 0b0100'0000;
static constexpr uint8_t  STATUS_RUNNING = 0b1000'0000;

static constexpr uint8_t REGISTER_COUNT = 4u;

typedef struct ToyVM {
    toyop_t ops[64];
    toyop_t traps[10];

    uint8_t memory[256];

    uint8_t registers[REGISTER_COUNT];

    uint8_t status;

    uint8_t address; // Set whenever an instruction needs an address
    uint8_t data0; // Set if a register or otherwise needs data from memory
    uint8_t data1; // Set sometimes if a register or otherwise needs data from memory
    uint8_t data2; // Set sometimes if a register or otherwise needs data from memory

    uint8_t ip; // Instruction pointer, used to tell the VM how far along in the program we are
    uint8_t sp; // Stack pointer, used for the address stack
    uint8_t op; // Operation pointer, used to ensure the correct opcode runs

    uint8_t cycle; // How many cycles since the current operation started execution
} toyvm_t;

static bool GetNegative(toyvm_t* vm) {
    return vm->status & STATUS_NEGATIVE;
}
static bool GetZero(toyvm_t* vm) {
    return vm->status & STATUS_ZERO;
}
static bool GetCarry(toyvm_t* vm) {
    return vm->status & STATUS_CARRY;
}
static bool GetRunning(toyvm_t* vm) {
    return vm->status & STATUS_RUNNING;
}

static void SetNegative(toyvm_t* vm, uint8_t value) {
    if (value > 127u) {
        vm->status = (vm->status & ~STATUS_NEGATIVE) | STATUS_NEGATIVE;
    } else {
        vm->status = vm->status & ~STATUS_NEGATIVE;
    }
}
static void SetZero(toyvm_t* vm, uint8_t value) {
    if (value == 0u) {
        vm->status = (vm->status & ~STATUS_ZERO) | STATUS_ZERO;
    } else {
        vm->status = vm->status & ~STATUS_ZERO;
    }
}

static uint8_t Read(toyvm_t* vm, uint8_t address) {
    return vm->memory[address];
}
static void Write(toyvm_t* vm, uint8_t address, uint8_t value) {
    if (address < ROM_START) {
        vm->memory[address] = value;
    }
}

static void NTRP(toyvm_t* vm) {
}
static void HALT(toyvm_t* vm) {
    vm->status = vm->status & ~STATUS_RUNNING;
}

static void NOOP(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->cycle = 0u;
            break;
        }
    }
}

//
// | TRAP | JPRR | JPIR | JPRA | JPIA | BNRR | BNIR | BNRA |
// | BNIA | BZRR | BZIR | BZRA | BZIA | BSLR | BSLI | BSRR |
// | BSRI | BNTR | BANR | BNTI | BANI | ADDR | SUBR | MULR |
// | DIVR | ADDI | SUBI | MULI | DIVI | LDRI | MVRA | MVAR |
// | MRRA | MRAR | MRAA | MOVA | MOVR | NOOP | NOOP | NOOP |
// | NOOP | NOOP | NOOP | NOOP | NOOP | NOOP | NOOP | NOOP |
// | NOOP | NOOP | NOOP | NOOP | NOOP | NOOP | NOOP | NOOP |
// | NOOP | NOOP | NOOP | NOOP | NOOP | NOOP | NOOP | NOOP |

static void TRAP(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            if (vm->data0 < 10) {
                vm->traps[vm->data0 % 10](vm);
            }
            vm->cycle = 0u;
            break;
        }
    }
}

// JumP Register Relative
static void JPRR(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->ip = (uint8_t)((int8_t)vm->ip + (int8_t)vm->registers[vm->data0 % REGISTER_COUNT]);
            vm->cycle = 0u;
            break;
        }
    }
}
// JumP Immediate Relative
static void JPIR(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->address = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->ip = (uint8_t)((int8_t)vm->ip + (int8_t)vm->address);
            vm->cycle = 0u;
            break;
        }
    }
}
// JumP Register Absolute
static void JPRA(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->ip = ROM_START + vm->registers[vm->data0 % REGISTER_COUNT];
            vm->cycle = 0u;
            break;
        }
    }
}
// JumP Immediate Absolute
static void JPIA(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->address = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->ip = ROM_START + vm->address;
            vm->cycle = 0u;
            break;
        }
    }
}
// Branch if Negative Register Relative
static void BNRR(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            if (GetNegative(vm)) {
                vm->cycle++;
            } else {
                vm->cycle = 0u;
            }
            break;
        }
        case 3 : {
            vm->ip = (uint8_t)((int8_t)vm->ip + (int8_t)vm->registers[vm->data0 % REGISTER_COUNT]);
            vm->cycle = 0u;
            break;
        }
    }
}
// Branch if Negative Immediate Relative
static void BNIR(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->address = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            if (GetNegative(vm)) {
                vm->cycle++;
            } else {
                vm->cycle = 0u;
            }
            break;
        }
        case 3 : {
            vm->ip = (uint8_t)((int8_t)vm->ip + (int8_t)vm->address);
            vm->cycle = 0u;
            break;
        }
    }
}
// Branch if Negative Register Absolute
static void BNRA(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            if (GetNegative(vm)) {
                vm->cycle++;
            } else {
                vm->cycle = 0u;
            }
            break;
        }
        case 3 : {
            vm->ip = ROM_START + vm->registers[vm->data0 % REGISTER_COUNT];
            vm->cycle = 0u;
            break;
        }
    }
}
// Branch if Negative Immediate Absolute
static void BNIA(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->address = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            if (GetNegative(vm)) {
                vm->cycle++;
            } else {
                vm->cycle = 0u;
            }
            break;
        }
        case 3 : {
            vm->ip = ROM_START + vm->address;
            vm->cycle = 0u;
            break;
        }
    }
}
// Branch if Negative Register Relative
static void BZRR(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            if (GetZero(vm)) {
                vm->cycle++;
            } else {
                vm->cycle = 0u;
            }
            break;
        }
        case 3 : {
            vm->ip = (uint8_t)((int8_t)vm->ip + (int8_t)vm->registers[vm->data0 % REGISTER_COUNT]);
            vm->cycle = 0u;
            break;
        }
    }
}
// Branch if Negative Immediate Relative
static void BZIR(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->address = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            if (GetZero(vm)) {
                vm->cycle++;
            } else {
                vm->cycle = 0u;
            }
            break;
        }
        case 3 : {
            vm->ip = (uint8_t)((int8_t)vm->ip + (int8_t)vm->address);
            vm->cycle = 0u;
            break;
        }
    }
}
// Branch if Negative Register Absolute
static void BZRA(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            if (GetZero(vm)) {
                vm->cycle++;
            } else {
                vm->cycle = 0u;
            }
            break;
        }
        case 3 : {
            vm->ip = ROM_START + vm->registers[vm->data0 % REGISTER_COUNT];
            vm->cycle = 0u;
            break;
        }
    }
}
// Branch if Negative Immediate Absolute
static void BZIA(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->address = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            if (GetZero(vm)) {
                vm->cycle++;
            } else {
                vm->cycle = 0u;
            }
            break;
        }
        case 3 : {
            vm->ip = vm->address;
            vm->cycle = 0u;
            break;
        }
    }
}
// Bit Shift Left Register
static void BSLR(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->data2 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 4 : {
            vm->registers[vm->data0 % REGISTER_COUNT] = vm->registers[vm->data1 % REGISTER_COUNT] << vm->registers[vm->data2 % REGISTER_COUNT];
            vm->cycle = 0u;
            break;
        }
    }
}
// Bit Shift Left Immediate
static void BSLI(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->data2 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 4 : {
            vm->registers[vm->data0 % REGISTER_COUNT] = vm->registers[vm->data1 % REGISTER_COUNT] << vm->data2;
            vm->cycle = 0u;
            break;
        }
    }
}
// Bit Shift Right Register
static void BSRR(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->data2 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 4 : {
            vm->registers[vm->data0 % REGISTER_COUNT] = vm->registers[vm->data1 % REGISTER_COUNT] >> vm->registers[vm->data2 % REGISTER_COUNT];
            vm->cycle = 0u;
            break;
        }
    }
}
// Bit Shift Right Immediate
static void BSRI(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->data2 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 4 : {
            vm->registers[vm->data0 % REGISTER_COUNT] = vm->registers[vm->data1 % REGISTER_COUNT] >> vm->data2;
            vm->cycle = 0u;
            break;
        }
    }
}
// Bitwise NoT Register
static void BNTR(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->registers[vm->data0 % REGISTER_COUNT] = ~vm->registers[vm->data1 % REGISTER_COUNT];
            vm->cycle = 0u;
            break;
        }
    }
}
// Bitwise ANd Register
static void BANR(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->data2 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 4 : {
            vm->registers[vm->data0 % REGISTER_COUNT] = vm->registers[vm->data1 % REGISTER_COUNT] & vm->registers[vm->data2 % REGISTER_COUNT];
            vm->cycle = 0u;
            break;
        }
    }
}
// Bitwise NoT Immediate
static void BNTI(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->registers[vm->data0 % REGISTER_COUNT] = ~vm->data1;
            vm->cycle = 0u;
            break;
        }
    }
}
// Bitwise ANd Immediate
static void BANI(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->data2 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 4 : {
            vm->registers[vm->data0 % REGISTER_COUNT] = vm->registers[vm->data1 % REGISTER_COUNT] & vm->data2;
            vm->cycle = 0u;
            break;
        }
    }
}
// ADD Register
static void ADDR(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->data2 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 4 : {
            vm->registers[vm->data0 % REGISTER_COUNT] = vm->registers[vm->data1 % REGISTER_COUNT] + vm->registers[vm->data2 % REGISTER_COUNT];
            SetNegative(vm, vm->registers[vm->data0 % REGISTER_COUNT]);
            SetZero(vm, vm->registers[vm->data0 % REGISTER_COUNT]);
            vm->cycle = 0u;
            break;
        }
    }
}
// SUB Register
static void SUBR(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->data2 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 4 : {
            vm->registers[vm->data0 % REGISTER_COUNT] = vm->registers[vm->data1 % REGISTER_COUNT] - vm->registers[vm->data2 % REGISTER_COUNT];
            SetNegative(vm, vm->registers[vm->data0 % REGISTER_COUNT]);
            SetZero(vm, vm->registers[vm->data0 % REGISTER_COUNT]);
            vm->cycle = 0u;
            break;
        }
    }
}
// MUL Register
static void MULR(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->data2 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 4 : {
            vm->registers[vm->data0 % REGISTER_COUNT] = vm->registers[vm->data1 % REGISTER_COUNT] * vm->registers[vm->data2 % REGISTER_COUNT];
            SetNegative(vm, vm->registers[vm->data0 % REGISTER_COUNT]);
            SetZero(vm, vm->registers[vm->data0 % REGISTER_COUNT]);
            vm->cycle = 0u;
            break;
        }
    }
}
// DIV Register
static void DIVR(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->data2 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 4 : {
            if (vm->registers[vm->data2 % REGISTER_COUNT] != 0u) {
                vm->registers[vm->data0 % REGISTER_COUNT] = vm->registers[vm->data1 % REGISTER_COUNT] / vm->registers[vm->data2 % REGISTER_COUNT];
            }
            SetNegative(vm, vm->registers[vm->data0 % REGISTER_COUNT]);
            SetZero(vm, vm->registers[vm->data0 % REGISTER_COUNT]);
            vm->cycle = 0u;
            break;
        }
    }
}
// ADD Immediate
static void ADDI(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->data2 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 4 : {
            vm->registers[vm->data0 % REGISTER_COUNT] = vm->registers[vm->data1 % REGISTER_COUNT] + vm->data2;
            SetNegative(vm, vm->registers[vm->data0 % REGISTER_COUNT]);
            SetZero(vm, vm->registers[vm->data0 % REGISTER_COUNT]);
            vm->cycle = 0u;
            break;
        }
    }
}
// SUB Immediate
static void SUBI(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->data2 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 4 : {
            vm->registers[vm->data0 % REGISTER_COUNT] = vm->registers[vm->data1 % REGISTER_COUNT] - vm->data2;
            SetNegative(vm, vm->registers[vm->data0 % REGISTER_COUNT]);
            SetZero(vm, vm->registers[vm->data0 % REGISTER_COUNT]);
            vm->cycle = 0u;
            break;
        }
    }
}
// MUL Immediate
static void MULI(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->data2 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 4 : {
            vm->registers[vm->data0 % REGISTER_COUNT] = vm->registers[vm->data1 % REGISTER_COUNT] * vm->data2;
            SetNegative(vm, vm->registers[vm->data0 % REGISTER_COUNT]);
            SetZero(vm, vm->registers[vm->data0 % REGISTER_COUNT]);
            vm->cycle = 0u;
            break;
        }
    }
}
// DIV Immediate
static void DIVI(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->data2 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 4 : {
            if (vm->data2 != 0u) vm->registers[vm->data0 % REGISTER_COUNT] = vm->registers[vm->data1 % REGISTER_COUNT] / vm->data2;
            SetNegative(vm, vm->registers[vm->data0 % REGISTER_COUNT]);
            SetZero(vm, vm->registers[vm->data0 % REGISTER_COUNT]);
            vm->cycle = 0u;
            break;
        }
    }
}
// LoaD Register Immediate
static void LDRI(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->registers[vm->data0 % REGISTER_COUNT] = vm->data1;
            vm->cycle = 0u;
            break;
        }
    }
}
// MoVe Register Address
static void MVRA(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->address = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            Write(vm, vm->address, vm->registers[vm->data0 % REGISTER_COUNT]);
            vm->cycle = 0u;
            break;
        }
    }
}
// MoVe Address Register
static void MVAR(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->address = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->registers[vm->data0 % REGISTER_COUNT] = Read(vm, vm->address);
            vm->cycle = 0u;
            break;
        }
    }
}
// Move Register addressing Register Address
static void MRRA(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            Write(vm, vm->registers[vm->data0 % REGISTER_COUNT], vm->registers[vm->data1 % REGISTER_COUNT]);
            vm->cycle = 0u;
            break;
        }
    }
}
// Move Register addressing Address Register
static void MRAR(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->registers[vm->data0 % REGISTER_COUNT] = Read(vm, vm->registers[vm->data1 % REGISTER_COUNT]);
            vm->cycle = 0u;
            break;
        }
    }
}
// Move Register addressing Address Address
static void MRAA(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            Write(vm, vm->registers[vm->data0 % REGISTER_COUNT], Read(vm, vm->registers[vm->data1 % REGISTER_COUNT]));
            vm->cycle = 0u;
            break;
        }
    }
}
// MOVe Address
static void MOVA(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->address = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            Write(vm, vm->address, Read(vm, vm->data1));
            vm->cycle = 0u;
            break;
        }
    }
}
// MOVe Register
static void MOVR(toyvm_t* vm) {
    switch(vm->cycle) {
        case 1 : {
            vm->data0 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 2 : {
            vm->data1 = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
            break;
        }
        case 3 : {
            vm->registers[vm->data0 % REGISTER_COUNT] = vm->registers[vm->data1 % REGISTER_COUNT];
            vm->cycle = 0u;
            break;
        }
    }
}

static toyvm_t* CreateToyVM() {
    toyvm_t* toy = (toyvm_t*)malloc(sizeof(toyvm_t));
    memset(&toy->memory[0], 0u, sizeof(uint8_t)*256);
    for(uint32_t i = 0u; i < 64; ++i) {
        if (i < 10) {
            toy->traps[i] = &NTRP;
        }
        toy->ops[i] = &NOOP;
    }

    toy->traps[0] = &HALT;

    toy->ops[0x00] = &TRAP;
    toy->ops[0x01] = &JPRR;
    toy->ops[0x02] = &JPIR;
    toy->ops[0x03] = &JPRA;
    toy->ops[0x04] = &JPIA;
    toy->ops[0x05] = &BNRR;
    toy->ops[0x06] = &BNIR;
    toy->ops[0x07] = &BNRA;
    toy->ops[0x08] = &BNIA;
    toy->ops[0x09] = &BZRR;
    toy->ops[0x0A] = &BZIR;
    toy->ops[0x0B] = &BZRA;
    toy->ops[0x0C] = &BZIA;
    toy->ops[0x0D] = &BSLR;
    toy->ops[0x0E] = &BSLI;
    toy->ops[0x0F] = &BSRR;
    toy->ops[0x10] = &BSRI;
    toy->ops[0x11] = &BNTR;
    toy->ops[0x12] = &BANR;
    toy->ops[0x13] = &BNTI;
    toy->ops[0x14] = &BANI;
    toy->ops[0x15] = &ADDR;
    toy->ops[0x16] = &SUBR;
    toy->ops[0x17] = &MULR;
    toy->ops[0x18] = &DIVR;
    toy->ops[0x19] = &ADDI;
    toy->ops[0x1A] = &SUBI;
    toy->ops[0x1B] = &MULI;
    toy->ops[0x1C] = &DIVI;
    toy->ops[0x1D] = &LDRI;
    toy->ops[0x1E] = &MVRA;
    toy->ops[0x1F] = &MVAR;
    toy->ops[0x20] = &MRRA;
    toy->ops[0x21] = &MRAR;
    toy->ops[0x22] = &MRAA;
    toy->ops[0x23] = &MOVA;
    toy->ops[0x24] = &MOVR;

    toy->registers[0] = 0u;
    toy->registers[1] = 0u;
    toy->registers[2] = 0u;
    toy->registers[3] = 0u;

    toy->status = 0b1000'0000;

    toy->address = 0u;
    toy->data0   = 0u;
    toy->data1   = 0u;
    toy->data2   = 0u;

    toy->ip = ROM_START;
    toy->sp = 0u;
    toy->op = 0u;

    toy->cycle = 0u;

    return toy;
}
static void DeleteToyVM(toyvm_t* vm) {
    free(vm);
}

static char* mnemonics[38] = {
    "trap\0", 
    "jprr\0", 
    "jpir\0", 
    "jpra\0", 
    "jpia\0", 
    "bnrr\0", 
    "bnir\0", 
    "bnra\0", 
    "bnia\0", 
    "bzrr\0", 
    "bzir\0", 
    "bzra\0", 
    "bzia\0", 
    "bslr\0", 
    "bsli\0", 
    "bsrr\0", 
    "bsri\0", 
    "bntr\0", 
    "banr\0", 
    "bnti\0", 
    "bani\0", 
    "addr\0", 
    "subr\0", 
    "mulr\0", 
    "divr\0", 
    "addi\0", 
    "subi\0", 
    "muli\0", 
    "divi\0", 
    "ldri\0", 
    "mvra\0", 
    "mvar\0", 
    "mrra\0", 
    "mrar\0", 
    "mraa\0", 
    "mova\0", 
    "movr\0", 
    "noop\0" 
};

static char* GetMnemonic(uint8_t op) {
    if (op > 37) {
        op = 37;
    }
    return mnemonics[op];
}

void DrawDebug(toyvm_t* vm) {
    for(uint32_t y = 0; y < 16; ++y) {
        for(uint32_t x = 0; x < 16; ++x) {
            printf("\r");
        }
        printf("\r");
    }
    printf("ip : 0x%02x, c : 0x%02x, r : %i, op : %s, A : 0x%02x, B : 0x%02x, C : 0x%02x, D : 0x%02x\n", vm->ip, vm->cycle, GetRunning(vm), GetMnemonic(vm->op), vm->registers[0], vm->registers[1], vm->registers[2], vm->registers[3]);
    for(uint32_t y = 0; y < 16; ++y) {
        for(uint32_t x = 0; x < 16; ++x) {
            printf("0x%02x ", vm->memory[x + y * 16]);
        }
        printf("%i\n", 16u+y*16u);
    }
    printf("\n\n");
}

static void RunToyVM(toyvm_t* vm) {
    while(GetRunning(vm)) {
        if (vm->cycle == 0u) {
            vm->op = Read(vm, vm->ip);
            vm->ip++;
            vm->cycle++;
        } else {
            vm->ops[vm->op % 0x40](vm);
        }

        if (vm->cycle == 0u) DrawDebug(vm);
    }
}

typedef enum {
    // Directives
    TOKEN_BYTE, TOKEN_PAIR, 
    // Literals
    TOKEN_REG_A, TOKEN_REG_B, TOKEN_REG_C, 
    TOKEN_REG_D, TOKEN_NULL_REG, TOKEN_INTEGER, 
    // Instructions
    TOKEN_TRAP, TOKEN_JPRR, TOKEN_JPIR, 
    TOKEN_JPRA, TOKEN_JPIA, TOKEN_BNRR, 
    TOKEN_BNIR, TOKEN_BNRA, TOKEN_BNIA, 
    TOKEN_BZRR, TOKEN_BZIR, TOKEN_BZRA, 
    TOKEN_BZIA, TOKEN_BSLR, TOKEN_BSLI, 
    TOKEN_BSRR, TOKEN_BSRI, TOKEN_BNTR, 
    TOKEN_BANR, TOKEN_BNTI, TOKEN_BANI, 
    TOKEN_ADDR, TOKEN_SUBR, TOKEN_MULR, 
    TOKEN_DIVR, TOKEN_ADDI, TOKEN_SUBI, 
    TOKEN_MULI, TOKEN_DIVI, TOKEN_LDRI, 
    TOKEN_MVRA, TOKEN_MVAR, TOKEN_MRRA, 
    TOKEN_MRAR, TOKEN_MRAA, TOKEN_MOVA, 
    TOKEN_MOVR, TOKEN_NOOP, 

    // Extra
    TOKEN_ERROR, TOKEN_EOF 
} tokentype_t;

typedef struct TokenType {
    const char* start;
    tokentype_t type;
    int length;
    int line;
} token_t;

typedef struct Scanner {
    const char* current;
    const char* start;
    int line;
} scanner_t;

typedef struct BytecodeRom {
    uint8_t rom[128];
    uint8_t pc;
} bcrom_t;

static scanner_t* s_scanner = NULL;

static char* ReadFile(const char* file) {
    FILE* filePointer = fopen(file, "rb");
    if (!filePointer) {
        printf("ERROR : FAILED TO READ FILE");
        return NULL;
    }

    fseek(filePointer, 0L, SEEK_END);
    size_t size = ftell(filePointer);
    rewind(filePointer);

    char* code = (char*)malloc(sizeof(char)*(size+1u));
    fread((void*)code, sizeof(char), size, filePointer);
    fclose(filePointer);
    code[size] = '\0';

    return code;
}

static void InitializeScanner(const char* source) {
    if (!s_scanner) {
        s_scanner = (scanner_t*)malloc(sizeof(scanner_t));

        s_scanner->current = source;
        s_scanner->start   = source;
        s_scanner->line    = 1;
    }
}
static void DeleteScanner() {
    if (s_scanner) {
        free(s_scanner);
        s_scanner = NULL;
    }
}

static char Advance() {
    s_scanner->current++;
    return s_scanner->current[-1];
}
static char Peek() {
    return s_scanner->current[0];
}
static char PeekNext() {
    return s_scanner->current[1];
}
static bool IsAtEnd() {
    return Peek() == '\0';
}
static bool Match(char expected) {
    if (IsAtEnd()) {
        return false;
    }
    if (Peek() != expected) {
        return false;
    }
    s_scanner->current++;
    return true;
}
static bool IsDigit(char c) {
    return c >= '0' && c <= '9';
}
static bool IsAlpha(char c) {
  return (c >= 'a' && c <= 'z') ||
         (c >= 'A' && c <= 'Z') ||
          c == '_';
}

static token_t MakeToken(tokentype_t type) {
    token_t token;
    token.start  = s_scanner->start;
    token.type   = type;
    token.length = (int)(s_scanner->current - s_scanner->start);
    token.line   = s_scanner->line;
    return token;
}
static token_t ErrorToken(const char* message) {
    token_t token;
    token.start  = message;
    token.type   = TOKEN_ERROR;
    token.length = (int)strlen(message);
    token.line   = s_scanner->line;
    return token;
}
static tokentype_t CheckKeyword(int start, int length, const char* rest, tokentype_t type) {
    if (((s_scanner->current - s_scanner->start) == start + length) && (memcmp(s_scanner->start + start, rest, length) == 0)) {
        return type;
    }
    return TOKEN_NOOP;
}

static void SkipWhitespace() {
    // We only skip non-newline whitespace characters
    // Newline is used to separate each instruction and pseudo-op
    // I also check for comments in this stage
    while(true) {
        char c = Peek();
        switch(c) {
            case ' ' : 
            case '\n' :
            case '\r' : 
            case '\t' : {
                Advance();
                break;
            }
            case '.' : // Currently I treat directives as comments to ease the initial implementation
            case ';' : {
                while(Peek() != '\n' && !IsAtEnd()) {
                    Advance();
                }
                break;
            }
            default : {
                return;
            }
        }
    }
}

static tokentype_t OperationType() {
    switch(s_scanner->start[0]) {
        case 'a' : {
            switch(s_scanner->start[3]) {
                case 'r' : {
                    return TOKEN_ADDR;
                    break;
                }
                case 'i' : {
                    return TOKEN_ADDI;
                    break;
                }
            }
            break;
        }
        case 'b' : {
            switch(s_scanner->start[1]) {
                case 'a' : {
                    switch(s_scanner->start[3]) {
                        case 'r' : {
                            return TOKEN_BANR;
                            break;
                        }
                        case 'i' : {
                            return TOKEN_BANI;
                            break;
                        }
                    }
                    break;
                }
                case 'n' : {
                    switch(s_scanner->start[2]) {
                        case 't' : {
                            switch(s_scanner->start[3]) {
                                case 'r' : {
                                    return TOKEN_BNTR;
                                    break;
                                }
                                case 'i' : {
                                    return TOKEN_BNTI;
                                    break;
                                }
                            }
                            break;
                        }
                        case 'r' : {
                            switch(s_scanner->start[3]) {
                                case 'r' : {
                                    return TOKEN_BNRR;
                                    break;
                                }
                                case 'a' : {
                                    return TOKEN_BNRA;
                                    break;
                                }
                            }
                            break;
                        }
                        case 'i' : {
                            switch(s_scanner->start[3]) {
                                case 'r' : {
                                    return TOKEN_BNIR;
                                    break;
                                }
                                case 'a' : {
                                    return TOKEN_BNIA;
                                    break;
                                }
                            }
                            break;
                        }
                    }
                    break;
                }
                case 's' : {
                    switch(s_scanner->start[2]) {
                        case 'l' : {
                            switch(s_scanner->start[3]) {
                                case 'r' : {
                                    return TOKEN_BSLR;
                                    break;
                                }
                                case 'i' : {
                                    return TOKEN_BSLI;
                                    break;
                                }
                            }
                            break;
                        }
                        case 'r' : {
                            switch(s_scanner->start[3]) {
                                case 'r' : {
                                    return TOKEN_BSRR;
                                    break;
                                }
                                case 'i' : {
                                    return TOKEN_BSRI;
                                    break;
                                }
                            }
                            break;
                        }
                    }
                    break;
                }
                case 'z' : {
                    switch(s_scanner->start[2]) {
                        case 'r' : {
                            switch(s_scanner->start[3]) {
                                case 'r' : {
                                    return TOKEN_BZRR;
                                    break;
                                }
                                case 'a' : {
                                    return TOKEN_BZRA;
                                    break;
                                }
                            }
                            break;
                        }
                        case 'i' : {
                            switch(s_scanner->start[3]) {
                                case 'r' : {
                                    return TOKEN_BZIR;
                                    break;
                                }
                                case 'a' : {
                                    return TOKEN_BZIA;
                                    break;
                                }
                            }
                            break;
                        }
                    }
                    break;
                }
            }
            break;
        }
        case 'd' : {
            switch(s_scanner->start[3]) {
                case 'r' : {
                    return TOKEN_DIVR;
                    break;
                }
                case 'i' : {
                    return TOKEN_DIVI;
                    break;
                }
            }
            break;
        }
        case 'j' : {
            switch(s_scanner->start[2]) {
                case 'r' : {
                    switch(s_scanner->start[3]) {
                        case 'r' : {
                            return TOKEN_JPRR;
                            break;
                        }
                        case 'a' : {
                            return TOKEN_JPRA;
                            break;
                        }
                    }
                    break;
                }
                case 'i' : {
                    switch(s_scanner->start[3]) {
                        case 'r' : {
                            return TOKEN_JPIR;
                            break;
                        }
                        case 'a' : {
                            return TOKEN_JPIA;
                            break;
                        }
                    }
                    break;
                }
            }
            break;
        }
        case 'l' : {
            return TOKEN_LDRI;
            break;
        }
        case 'm' : {
            switch(s_scanner->start[1]) {
                case 'o' : {
                    switch(s_scanner->start[3]) {
                        case 'r' : {
                            return TOKEN_MOVR;
                            break;
                        }
                        case 'a' : {
                            return TOKEN_MOVA;
                            break;
                        }
                    }
                    break;
                }
                case 'u' : {
                    switch(s_scanner->start[3]) {
                        case 'r' : {
                            return TOKEN_MULR;
                            break;
                        } 
                        case 'i' : {
                            return TOKEN_MULI;
                            break;
                        }
                    }
                    break;
                }
                case 'v' : {
                    switch(s_scanner->start[2]) {
                        case 'a' : {
                            return TOKEN_MVAR;
                            break;
                        }
                        case 'r' : {
                            return TOKEN_MVRA;
                            break;
                        }
                    }
                    break;
                }
                case 'r' : {
                    switch(s_scanner->start[2]) {
                        case 'r' : {
                            return TOKEN_MRRA;
                            break;
                        }
                        case 'a' : {
                            return TOKEN_MRAR;
                            break;
                        }
                    }
                    break;
                }
            }
            break;
        }
        case 's' : {
            switch(s_scanner->start[3]) {
                case 'r' : {
                    return TOKEN_SUBR;
                    break;
                }
                case 'i' : {
                    return TOKEN_SUBI;
                    break;
                }
            }
            break;
        }
        case 't' : {
            return CheckKeyword(1, 3, "rap", TOKEN_TRAP);
            break;
        }
        default : {
            break;
        }
    }
    return TOKEN_NOOP;
}
static tokentype_t RegisterType() {
    switch(s_scanner->start[1]) {
        case 'A' : {
            return TOKEN_REG_A;
            break;
        }
        case 'B' : {
            return TOKEN_REG_B;
            break;
        }
        case 'C' : {
            return TOKEN_REG_C;
            break;
        }
        case 'D' : {
            return TOKEN_REG_D;
            break;
        }
    }
    return TOKEN_NULL_REG;
}

static token_t Number() {
    while(IsDigit(Peek())) {
        Advance();
    }

    // Needed for when the number is a hexadecimal, which is ideally always
    if (Peek() == 'x' && IsDigit(PeekNext())) {
        Advance();

        while(IsDigit(Peek()) || IsAlpha(Peek())) {
            Advance();
        }
    }

    return MakeToken(TOKEN_INTEGER);
}
static token_t Operation() {
    while(IsAlpha(Peek()) && !IsAtEnd()) {
        Advance();
    }
    return MakeToken(OperationType());
}
static token_t Register() {
    return MakeToken(RegisterType());
}

static token_t ScanToken() {
    SkipWhitespace();

    s_scanner->start = s_scanner->current;
    if (IsAtEnd()) {
        return MakeToken(TOKEN_EOF);
    }

    char c = Advance();
    if (IsDigit(c)) {
        return Number();
    }
    if (IsAlpha(c)) {
        return Operation();
    }
    if (c == '$') {
        Advance();
        return Register();
    }

    return ErrorToken("ERR-0 : Unexpected character.\n");
}

static void Assemble(const char* source, uint8_t* rom) {
    bcrom_t bytecode;
    memset(&bytecode.rom[0], 0u, sizeof(uint8_t)*128u);
    bytecode.pc = 0u;
    InitializeScanner(source);
    while(true) {
        token_t token = ScanToken();
        if (token.type == TOKEN_EOF) {
            break;
        }

        if (token.type >= TOKEN_REG_A && token.type <= TOKEN_REG_D) {
            bytecode.rom[bytecode.pc] = (token.type - TOKEN_REG_A) % REGISTER_COUNT;
            bytecode.pc++;
        }
        if (token.type >= TOKEN_TRAP && token.type <= TOKEN_NOOP) {
            bytecode.rom[bytecode.pc] = (token.type - TOKEN_TRAP) % 64u;
            bytecode.pc++;
        }
        if (token.type == TOKEN_INTEGER) {
            bytecode.rom[bytecode.pc] = (uint8_t)strtol(token.start, NULL, 16);
            bytecode.pc++;
        }

        // bytecode.rom[bytecode.pc] = 0u;
        // bytecode.pc++;
    }

    for(uint32_t i = 0u; i < 128u; ++i) {
        rom[i] = bytecode.rom[i];
    }
}

int main() {
    uint8_t* rom = (uint8_t*)malloc(sizeof(uint8_t)*ROM_SIZE);
    memset(&rom[0], 0u, sizeof(uint8_t)*ROM_SIZE);

    Assemble(ReadFile("./rom.asm"), &rom[0]);

    toyvm_t* toy = CreateToyVM();
    for(uint8_t i = ROM_START; i < ROM_START+ROM_SIZE; ++i) {
        toy->memory[i] = rom[i-ROM_START];
    }
    toy->memory[0xff] = rom[ROM_SIZE-1u];

    RunToyVM(toy);
    for(uint32_t i = OUT_START; i < OUT_START+OUT_SIZE; ++i) {
        printf("%c", toy->memory[i]);
    }
    DeleteToyVM(toy);
    return 0;
}