#include <include/ARM/ARM7.hpp>
#include <include/ARM/ArmInstructions.hpp>
#include <include/ARM/ArmTypes.hpp>
#include <include/Types.hpp>
#include <include/Utilties/Functor.hpp>
#include <include/Utilties/Helpers.hpp>
#include <bit>
#include <cstring>
#include <utility>

namespace arm
{
namespace
{
/// @brief Determine the result of the overflow flag for addition operation: result = op1 + op2
/// @param op1 Addition operand
/// @param op2 Addition operand
/// @param result Addition result
/// @return State of overflow flag after addition
bool AdditionOverflow(u32 op1, u32 op2, u32 result) { return (~(op1 ^ op2) & ((op1 ^ result)) & U32_MSB) != 0; }

/// @brief Determine the result of the overflow flag for subtraction operation: result = op1 - op2
/// @param op1 Subtraction operand
/// @param op2 Subtraction operand
/// @param result Subtraction result
/// @return State of overflow flag after subtraction
bool SubtractionOverflow(u32 op1, u32 op2, u32 result) { return ((op1 ^ op2) & ((op1 ^ result)) & U32_MSB) != 0; }

/// @brief Calculate the result of a THUMB add or add w/ carry operation, along with the carry and overflow flags.
/// @param op1 First addition operand.
/// @param op2 Second addition operand.
/// @param result Result of addition, returned by reference.
/// @param carry Carry flag, defaults to 0 meaning non ADC operation.
/// @return Pair of {carry_flag, overflow_flag}.
std::pair<bool, bool> Add32(u32 op1, u32 op2, u32& result, bool carry = 0)
{
    u64 result64 = static_cast<u64>(op1) + static_cast<u64>(op2) + static_cast<u64>(carry);
    result = result64 & U32_MAX;
    bool c = (result64 > U32_MAX);
    bool v = AdditionOverflow(op1, op2, result);
    return {c, v};
}

/// @brief Calculate the result of a THUMB sub or sub w/ carry operation, along with the carry and overflow flags.
/// @param op1 First subtraction operand.
/// @param op2 Second subtraction operand.
/// @param result Result of subtraction (op1 - op2), returned by reference.
/// @param sbc Whether this is a subtract with carry operation.
/// @param carry Current value of carry flag.
/// @return Pair of {carry_flag, overflow_flag}.
std::pair<bool, bool> Sub32(u32 op1, u32 op2, u32& result, bool sbc = false, bool carry = 0)
{
    u64 result64;
    bool c;

    if (sbc)
    {
        result64 = static_cast<u64>(op1) + static_cast<u64>(~op2) + static_cast<u64>(carry);
        c = (result64 > U32_MAX);
    }
    else
    {
        result64 = static_cast<u64>(op1) + static_cast<u64>(~op2 + 1);
        c = op1 >= op2;
    }

    result = result64 & U32_MAX;
    bool v = SubtractionOverflow(op1, op2, result);
    return {c, v};
}
}  // namespace

int ARM7::ExecuteBranchAndExchange(u32 const instruction)
{
    auto const flags = std::bit_cast<BranchAndExchange::Flags>(instruction);
    u32 const pc = reg_.ReadRegister(flags.Rn);
    auto const state = (pc & 0x01) ? OperatingState::THUMB : OperatingState::ARM;
    reg_.SetOperatingState(state);
    reg_.SetPC(pc);
    flushPipeline_ = true;
    return 0;
}

int ARM7::ExecuteBlockDataTransfer(u32 const instruction)
{
    auto const flags = std::bit_cast<BlockDataTransfer::Flags>(instruction);
    int cycles = 0;
    u16 regList = flags.RegisterList;
    bool const emptyRlist = regList == 0;
    bool const wbIndexInList = flags.W && (regList & (0x01 << flags.Rn));
    bool const wbIndexFirstInList = wbIndexInList && !flags.L && ((((0x01 << flags.Rn) - 1) & regList) == 0);

    OperatingMode mode = reg_.GetOperatingMode();
    bool const r15InList = (regList & 0x8000) == 0x8000;

    if (regList == 0)
    {
        regList = 0x8000;
    }

    if (flags.S)
    {
        if (r15InList)
        {
            if (!flags.L)
            {
                mode = OperatingMode::User;
            }
        }
        else
        {
            mode = OperatingMode::User;
        }
    }

    int const xferCnt = std::popcount(regList);
    u32 const baseAddr = reg_.ReadRegister(flags.Rn);
    u32 minAddr = 0;
    u32 wbAddr = 0;
    bool const preIndexOffset = flags.P;

    if (flags.U)
    {
        minAddr = preIndexOffset ? (baseAddr + 4) : baseAddr;

        if (preIndexOffset)
        {
            wbAddr = minAddr + (4 * (xferCnt - 1));
        }
        else
        {
            wbAddr = minAddr + (4 * xferCnt);
        }

        if (emptyRlist)
        {
            wbAddr = baseAddr + 0x40;
        }
    }
    else
    {
        if (preIndexOffset)
        {
            minAddr = baseAddr - (4 * xferCnt);
            wbAddr = minAddr;
        }
        else
        {
            minAddr = baseAddr - (4 * (xferCnt - 1));
            wbAddr = minAddr - 4;
        }

        if (emptyRlist)
        {
            minAddr = baseAddr - (preIndexOffset ? 0x40 : 0x3C);
            wbAddr = baseAddr - 0x40;
        }
    }

    u8 regIndex = 0;
    u32 addr = minAddr;

    while (regList != 0)
    {
        if (regList & 0x01)
        {
            if (flags.L)
            {
                auto [readValue, readCycles] = ReadMemory_(addr, DataSize::WORD);
                cycles += readCycles;

                if (regIndex == PC_INDEX)
                {
                    flushPipeline_ = true;

                    if (flags.S)
                    {
                        reg_.LoadSPSR();
                    }
                }

                reg_.WriteRegister(regIndex, readValue, mode);
            }
            else
            {
                u32 regValue = reg_.ReadRegister(regIndex, mode);

                if (regIndex == PC_INDEX)
                {
                    regValue += 4;
                }
                else if ((regIndex == flags.Rn) && !wbIndexFirstInList)
                {
                    regValue = wbAddr;
                }

                cycles += WriteMemory_(addr, regValue, DataSize::WORD);
            }

            addr += 4;
        }

        ++regIndex;
        regList >>= 1;
    }

    if (flags.W && !(wbIndexInList && flags.L))
    {
        reg_.WriteRegister(flags.Rn, wbAddr);
    }

    if (flags.L)
    {
        ++cycles;
    }

    return cycles;
}

int ARM7::ExecuteBranch(u32 const instruction)
{
    auto const flags = std::bit_cast<Branch::Flags>(instruction);
    i32 const offset = SignExtend<i32, 25>(flags.Offset << 2);

    if (flags.L)
    {
        reg_.WriteRegister(LR_INDEX, (reg_.GetPC() - 4) & 0xFFFF'FFFC);
    }

    reg_.SetPC(reg_.GetPC() + offset);
    flushPipeline_ = true;
    return 0;
}

int ARM7::ExecuteArmSoftwareInterrupt(u32 const instruction)
{
    (void)instruction;
    u32 cpsr = reg_.GetCPSR();
    reg_.SetOperatingMode(OperatingMode::Supervisor);
    reg_.WriteRegister(LR_INDEX, reg_.GetPC() - 4);
    reg_.SetIrqDisabled(true);
    reg_.SetSPSR(cpsr);
    reg_.SetPC(SWI_VECTOR);
    flushPipeline_ = true;
    return 0;
}

int ARM7::ExecuteUndefined(u32 const instruction)
{
    (void)instruction;
    u32 cpsr = reg_.GetCPSR();
    reg_.SetOperatingMode(OperatingMode::Undefined);
    reg_.WriteRegister(LR_INDEX, reg_.GetPC() - 4);
    reg_.SetIrqDisabled(true);
    reg_.SetSPSR(cpsr);
    reg_.SetPC(UNDEFINED_INSTR_VECTOR);
    flushPipeline_ = true;
    return 0;
}

int ARM7::ExecuteSingleDataTransfer(u32 const instruction)
{
    auto const flags = std::bit_cast<SingleDataTransfer::Flags>(instruction);
    int cycles = 0;
    u32 offset;

    if (flags.I)
    {
        auto regFlags = std::bit_cast<SingleDataTransfer::RegOffset>(instruction);
        offset = reg_.ReadRegister(regFlags.Rm);

        switch (regFlags.ShiftType)
        {
            case 0b00:  // LSL
                offset <<= regFlags.ShiftAmount;
                break;
            case 0b01:  // LSR
                offset = regFlags.ShiftAmount ? (offset >> regFlags.ShiftAmount) : 0;
                break;
            case 0b10:  // ASR
            {
                bool msbSet = offset & U32_MSB;

                if (regFlags.ShiftAmount)
                {
                    for (u8 i = 0; i < regFlags.ShiftAmount; ++i)
                    {
                        offset >>= 1;
                        offset |= (msbSet ? U32_MSB : 0);
                    }
                }
                else
                {
                    offset = msbSet ? U32_MAX : 0;
                }

                break;
            }
            case 0b11:  // ROR, RRX
            {
                if (regFlags.ShiftAmount)
                {
                    offset = std::rotr(offset, regFlags.ShiftAmount);
                }
                else
                {
                    offset >>= 1;
                    offset |= (reg_.IsCarry() ? U32_MSB : 0);
                }

                break;
            }
        }
    }
    else
    {
        auto immFlags = std::bit_cast<SingleDataTransfer::ImmOffset>(instruction);
        offset = immFlags.Imm;
    }

    u32 addr = reg_.ReadRegister(flags.Rn);
    bool const preIndex = flags.P;
    bool ignoreWriteback = false;
    auto const length = flags.B ? DataSize::BYTE : DataSize::WORD;

    if (preIndex)
    {
        addr += (flags.U ? offset : -offset);
    }

    if (flags.L)
    {
        auto [val, readCycles] = ReadMemory_(addr, length);
        cycles += readCycles;

        if ((length == DataSize::WORD) && ((addr & 0x03)))
        {
            val = std::rotr(val, (addr & 0x03) * 8);
        }

        reg_.WriteRegister(flags.Rd, val);
        flushPipeline_ = flags.Rd == PC_INDEX;
        ignoreWriteback = flags.Rd == flags.Rn;
    }
    else
    {
        u32 val = reg_.ReadRegister(flags.Rd);

        if (flags.Rd == PC_INDEX)
        {
            val += 4;
        }

        cycles += WriteMemory_(addr, val, length);
    }

    if (!preIndex)
    {
        addr += (flags.U ? offset : -offset);
    }

    if (!ignoreWriteback && (flags.W || !preIndex))
    {
        reg_.WriteRegister(flags.Rn, addr);
    }

    if (flags.L)
    {
        ++cycles;
    }

    return cycles;
}

int ARM7::ExecuteSingleDataSwap(u32 const instruction)
{
    auto const flags = std::bit_cast<SingleDataSwap::Flags>(instruction);
    u32 const addr = reg_.ReadRegister(flags.Rn);
    auto const length = flags.B ? DataSize::BYTE : DataSize::WORD;

    auto [memValue, readCycles] = ReadMemory_(addr, length);
    u32 regValue = reg_.ReadRegister(flags.Rm);

    if ((length == DataSize::WORD) && (addr & 0x03))
    {
        memValue = std::rotr(memValue, (addr & 0x03) * 8);
    }

    int const writeCycles = WriteMemory_(addr, regValue, length);
    reg_.WriteRegister(flags.Rd, memValue);

    return readCycles + writeCycles;
}

int ARM7::ExecuteMultiply(u32 const instruction)
{
    auto const flags = std::bit_cast<Multiply::Flags>(instruction);
    int cycles = 0;
    u32 const Rm = reg_.ReadRegister(flags.Rm);
    u32 const Rs = reg_.ReadRegister(flags.Rs);
    u32 const Rn = reg_.ReadRegister(flags.Rn);

    if (((Rs & 0xFFFF'FF00) == 0xFFFF'FF00) || ((Rs & 0xFFFF'FF00) == 0))
    {
        cycles = 1;
    }
    else if (((Rs & 0xFFFF'0000) == 0xFFFF'0000) || ((Rs & 0xFFFF'0000) == 0))
    {
        cycles = 2;
    }
    else if (((Rs & 0xFF00'0000) == 0xFF00'0000) || ((Rs & 0xFF00'0000) == 0))
    {
        cycles = 3;
    }
    else
    {
        cycles = 4;
    }

    i64 result = Rm * Rs;

    if (flags.A)
    {
        result += Rn;
        ++cycles;
    }

    if (flags.S)
    {
        reg_.SetNegative(result & U32_MSB);
        reg_.SetZero(result == 0);
    }

    reg_.WriteRegister(flags.Rd, result & U32_MAX);
    return cycles;
}

int ARM7::ExecuteMultiplyLong(u32 const instruction)
{
    auto const flags = std::bit_cast<MultiplyLong::Flags>(instruction);
    int cycles = flags.A ? 2 : 1;
    u32 const Rm = reg_.ReadRegister(flags.Rm);
    u32 const Rs = reg_.ReadRegister(flags.Rs);
    u32 const RdHi = reg_.ReadRegister(flags.RdHi);
    u32 const RdLo = reg_.ReadRegister(flags.RdLo);
    u64 const RdHiLo = (static_cast<u64>(RdHi) << 32) | RdLo;
    u64 result;

    if (flags.U)
    {
        // Signed
        if (((Rs & 0xFFFF'FF00) == 0xFFFF'FF00) || ((Rs & 0xFFFF'FF00) == 0))
        {
            cycles += 1;
        }
        else if (((Rs & 0xFFFF'0000) == 0xFFFF'0000) || ((Rs & 0xFFFF'0000) == 0))
        {
            cycles += 2;
        }
        else if (((Rs & 0xFF00'0000) == 0xFF00'0000) || ((Rs & 0xFF00'0000) == 0))
        {
            cycles += 3;
        }
        else
        {
            cycles += 4;
        }

        i64 op1 = Rm;
        i64 op2 = Rs;
        i64 op3 = RdHiLo;

        if (op1 & U32_MSB)
        {
            op1 |= 0xFFFF'FFFF'0000'0000;
        }

        if (op2 & U32_MSB)
        {
            op2 |= 0xFFFF'FFFF'0000'0000;
        }

        i64 signedResult = flags.A ? ((op1 * op2) + op3) : (op1 * op2);
        result = static_cast<u64>(signedResult);
    }
    else
    {
        // Unsigned
        if ((Rs & 0xFFFF'FF00) == 0)
        {
            cycles += 1;
        }
        else if ((Rs & 0xFFFF'0000) == 0)
        {
            cycles += 2;
        }
        else if ((Rs & 0xFF00'0000) == 0)
        {
            cycles += 3;
        }
        else
        {
            cycles += 4;
        }

        u64 op1 = Rm;
        u64 op2 = Rs;
        u64 op3 = RdHiLo;
        result = flags.A ? ((op1 * op2) + op3) : (op1 * op2);
    }

    if (flags.S)
    {
        reg_.SetNegative(result & U64_MSB);
        reg_.SetZero(result == 0);
    }

    reg_.WriteRegister(flags.RdHi, result >> 32);
    reg_.WriteRegister(flags.RdLo, result & U32_MAX);
    return cycles;
}

int ARM7::ExecuteHalfwordDataTransfer(u32 const instruction)
{
    int cycles = 0;
    u32 addr;
    u32 offset;
    u8 Rd;
    u8 Rn;
    bool s;
    bool h;
    bool up;
    bool preIndex;
    bool load;
    bool writeBack;
    bool ignoreWriteBack = false;

    if (HalfwordDataTransferRegOffset::IsInstanceOf(instruction))
    {
        auto const flags = std::bit_cast<HalfwordDataTransferRegOffset::Flags>(instruction);
        offset = reg_.ReadRegister(flags.Rm);
        addr = reg_.ReadRegister(flags.Rn);
        Rd = flags.Rd;
        Rn = flags.Rn;
        s = flags.S;
        h = flags.H;
        up = flags.U;
        preIndex = flags.P;
        load = flags.L;
        writeBack = flags.W;
    }
    else
    {
        auto const flags = std::bit_cast<HalfwordDataTransferImmOffset::Flags>(instruction);
        offset = (flags.OffsetHi << 4) | flags.OffsetLo;
        addr = reg_.ReadRegister(flags.Rn);
        Rd = flags.Rd;
        Rn = flags.Rn;
        s = flags.S;
        h = flags.H;
        up = flags.U;
        preIndex = flags.P;
        load = flags.L;
        writeBack = flags.W;
    }

    if (preIndex)
    {
        addr += (up ? offset : -offset);
    }

    if (load)
    {
        bool misaligned = addr & 0x01;
        flushPipeline_ = Rd == PC_INDEX;
        ignoreWriteBack = Rd == Rn;

        // LDRH Rd,[odd]   -->  LDRH Rd,[odd-1] ROR 8
        // LDRSH Rd,[odd]  -->  LDRSB Rd,[odd]

        if (s)
        {
            i32 val;

            if (misaligned && h)
            {
                // Convert LDRSH into LDRSB
                h = false;
            }

            if (h)
            {
                // S = 1, H = 1
                auto [halfword, readCycles] = ReadMemory_(addr, DataSize::HALFWORD);
                cycles += readCycles;
                val = SignExtend<i32, 15>(halfword);
            }
            else
            {
                // S = 1, H = 0
                auto [byte, readCycles] = ReadMemory_(addr, DataSize::BYTE);
                cycles += readCycles;
                val = SignExtend<i32, 7>(byte);
            }

            reg_.WriteRegister(Rd, val);
        }
        else
        {
            // S = 0, H = 1
            auto [halfword, readCycles] = ReadMemory_(addr, DataSize::HALFWORD);
            cycles += readCycles;

            if (misaligned)
            {
                halfword = std::rotr(halfword, 8);
            }

            reg_.WriteRegister(Rd, halfword);
        }
    }
    else
    {
        // S = 0, H = 1
        u16 halfword = reg_.ReadRegister(Rd);

        if (Rd == PC_INDEX)
        {
            halfword += 4;
        }

        int writeCycles = WriteMemory_(addr, halfword, DataSize::HALFWORD);
        cycles += writeCycles;
    }

    if (!preIndex)
    {
        addr += (up ? offset : -offset);
    }

    if (!ignoreWriteBack && (writeBack || !preIndex))
    {
        reg_.WriteRegister(Rn, addr);
    }

    if (load)
    {
        ++cycles;
    }

    return cycles;
}

int ARM7::ExecutePSRTransferMRS(u32 const instruction)
{
    auto const flags = std::bit_cast<PSRTransferMRS::Flags>(instruction);
    u32 val = flags.Ps ? reg_.GetSPSR() : reg_.GetCPSR();
    reg_.WriteRegister(flags.Rd, val);
    return 0;
}

int ARM7::ExecutePSRTransferMSR(u32 const instruction)
{
    auto const flags = std::bit_cast<PSRTransferMSR::Flags>(instruction);
    u32 val;

    if (flags.I)
    {
        auto const immFlags = std::bit_cast<PSRTransferMSR::ImmSrc>(instruction);
        val = std::rotr(immFlags.Imm, immFlags.Rotate * 2);
    }
    else
    {
        auto const regFlags = std::bit_cast<PSRTransferMSR::RegSrc>(instruction);
        val = reg_.ReadRegister(regFlags.Rm);
    }

    u32 mask = flags.SetFlags ? 0xFF00'0000 : 0;

    if (reg_.GetOperatingMode() != OperatingMode::User)
    {
        mask |= flags.SetStatus ? 0x00FF'0000 : 0;
        mask |= flags.SetExtension ? 0x0000'FF00 : 0;
        mask |= flags.SetControl ? 0x0000'00FF : 0;
    }

    if (mask == 0)
    {
        return 0;
    }

    val &= mask;

    if (flags.Pd)
    {
        u32 spsr = reg_.GetSPSR();
        spsr &= ~mask;
        spsr |= val;
        reg_.SetSPSR(spsr);
    }
    else
    {
        u32 cpsr = reg_.GetCPSR();
        cpsr &= ~mask;
        cpsr |= val;
        reg_.SetCPSR(cpsr);
    }

    return 0;
}

int ARM7::ExecuteDataProcessing(u32 const instruction)
{
    auto const flags = std::bit_cast<DataProcessing::Flags>(instruction);
    int cycles = 0;
    u32 op1 = reg_.ReadRegister(flags.Rn);
    u32 op2;

    bool carry = reg_.IsCarry();
    bool overflow = reg_.IsOverflow();

    if (flags.I)
    {
        // Rotated immediate value
        auto const op2SrcFlags = std::bit_cast<DataProcessing::RotatedImmSrc>(instruction);
        op2 = op2SrcFlags.Imm;
        u8 rotate = op2SrcFlags.Rotate << 1;
        carry = op2 & (0x01 << (rotate - 1));
        op2 = std::rotr(op2, rotate);
    }
    else
    {
        // Shifted register value
        u8 shiftType;
        u8 shiftAmount;

        if (flags.RegShift)
        {
            // Register shifted by register
            auto const op2SrcFlags = std::bit_cast<DataProcessing::RegShiftedRegSrc>(instruction);
            op2 = reg_.ReadRegister(op2SrcFlags.Rm);
            shiftType = op2SrcFlags.ShiftOp;
            shiftAmount = reg_.ReadRegister(op2SrcFlags.Rs) & U8_MAX;

            if (flags.Rn == PC_INDEX)
            {
                op1 += 4;
            }

            if (op2SrcFlags.Rm == PC_INDEX)
            {
                op2 += 4;
            }

            ++cycles;
        }
        else
        {
            // Register shifted by immediate
            auto const op2SrcFlags = std::bit_cast<DataProcessing::ImmShiftedRegSrc>(instruction);
            op2 = reg_.ReadRegister(op2SrcFlags.Rm);
            shiftType = op2SrcFlags.ShiftOp;
            shiftAmount = op2SrcFlags.Imm;
        }

        switch (shiftType)
        {
            case 0b00:  // LSL
            {
                if (shiftAmount >= 32)
                {
                    carry = (shiftAmount == 32) ? (op2 & 0x01) : false;
                    op2 = 0;
                }
                else if (shiftAmount != 0)
                {
                    carry = op2 & (U32_MSB >> (shiftAmount - 1));
                    op2 <<= shiftAmount;
                }

                break;
            }
            case 0b01:  // LSR
            {
                if (shiftAmount >= 32)
                {
                    carry = (shiftAmount == 32) ? (op2 & U32_MSB) : false;
                    op2 = 0;
                }
                else if (shiftAmount != 0)
                {
                    carry = op2 & (0x01 << (shiftAmount - 1));
                    op2 >>= shiftAmount;
                }
                else if (!flags.RegShift)
                {
                    carry = op2 & U32_MSB;
                    op2 = 0;
                }

                break;
            }
            case 0b10:  // ASR
            {
                bool msbSet = op2 & U32_MSB;

                if (shiftAmount >= 32)
                {
                    carry = msbSet;
                    op2 = msbSet ? U32_MAX : 0;
                }
                else if (shiftAmount != 0)
                {
                    carry = op2 & (0x01 << (shiftAmount - 1));

                    for (u8 i = 0; i < shiftAmount; ++i)
                    {
                        op2 >>= 1;
                        op2 |= (msbSet ? U32_MSB : 0);
                    }
                }
                else if (!flags.RegShift)
                {
                    carry = msbSet;
                    op2 = msbSet ? U32_MAX : 0;
                }

                break;
            }
            case 0b11:  // ROR, RRX
            {
                if (shiftAmount > 32)
                {
                    shiftAmount %= 32;
                }

                if (shiftAmount == 0)
                {
                    if (!flags.RegShift)
                    {
                        carry = op2 & 0x01;
                        op2 >>= 1;
                        op2 |= (reg_.IsCarry() ? U32_MSB : 0);
                    }
                }
                else
                {
                    carry = op2 & (0x01 << (shiftAmount - 1));
                    op2 = std::rotr(op2, shiftAmount);
                }

                break;
            }
        }
    }

    u32 result;
    bool saveResult = true;
    bool updateOverflowFlag = true;

    switch (flags.OpCode)
    {
        case 0b0000:  // AND
            result = op1 & op2;
            updateOverflowFlag = false;
            break;
        case 0b0001:  // EOR
            result = op1 ^ op2;
            updateOverflowFlag = false;
            break;
        case 0b0010:  // SUB
            std::tie(carry, overflow) = Sub32(op1, op2, result);
            break;
        case 0b0011:  // RSB
            std::tie(carry, overflow) = Sub32(op2, op1, result);
            break;
        case 0b0100:  // ADD
            std::tie(carry, overflow) = Add32(op1, op2, result);
            break;
        case 0b0101:  // ADC
            std::tie(carry, overflow) = Add32(op1, op2, result, reg_.IsCarry());
            break;
        case 0b0110:  // SBC
            std::tie(carry, overflow) = Sub32(op1, op2, result, true, reg_.IsCarry());
            break;
        case 0b0111:  // RSC
            std::tie(carry, overflow) = Sub32(op2, op1, result, true, reg_.IsCarry());
            break;
        case 0b1000:  // TST
            result = op1 & op2;
            updateOverflowFlag = false;
            saveResult = false;
            break;
        case 0b1001:  // TEQ
            result = op1 ^ op2;
            updateOverflowFlag = false;
            saveResult = false;
            break;
        case 0b1010:  // CMP
            std::tie(carry, overflow) = Sub32(op1, op2, result);
            saveResult = false;
            break;
        case 0b1011:  // CMN
            std::tie(carry, overflow) = Add32(op1, op2, result);
            saveResult = false;
            break;
        case 0b1100:  // ORR
            result = op1 | op2;
            updateOverflowFlag = false;
            break;
        case 0b1101:  // MOV
            result = op2;
            updateOverflowFlag = false;
            break;
        case 0b1110:  // BIC
            result = op1 & ~op2;
            updateOverflowFlag = false;
            break;
        case 0b1111:  // MVN
            result = ~op2;
            updateOverflowFlag = false;
            break;
    }

    if (flags.S)
    {
        if (flags.Rd == PC_INDEX)
        {
            reg_.LoadSPSR();
            flushPipeline_ = saveResult;
        }
        else
        {
            reg_.SetNegative(result & U32_MSB);
            reg_.SetZero(result == 0);
            reg_.SetCarry(carry);

            if (updateOverflowFlag)
            {
                reg_.SetOverflow(overflow);
            }
        }
    }

    if (saveResult)
    {
        if (!flags.S && (flags.Rd == PC_INDEX))
        {
            flushPipeline_ = true;
        }

        reg_.WriteRegister(flags.Rd, result);
    }

    return cycles;
}
}  // namespace arm
