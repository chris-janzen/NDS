#include <include/ARM/ARM7.hpp>
#include <include/ARM/ArmTypes.hpp>
#include <include/ARM/ThumbInstructions.hpp>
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
/// @param carry Carry flag, defaults to 1 meaning non SBC operation.
/// @return Pair of {carry_flag, overflow_flag}.
std::pair<bool, bool> Sub32(u32 op1, u32 op2, u32& result, bool carry = 1)
{
    u32 carryVal = carry ? 0 : 1;
    carryVal = ~carryVal + 1;
    u64 result64 = static_cast<u64>(op1) + static_cast<u64>(~op2 + 1) + static_cast<u64>(carryVal);
    result = result64 & U32_MAX;
    bool c = op1 >= op2;
    bool v = SubtractionOverflow(op1, op2, result);
    return {c, v};
}

/// @brief Determine the number of internal cycles needed to perform a multiplication op.
/// @param val Current value in destination register.
/// @return Number of internal cycles.
int InternalMultiplyCycles(u32 val)
{
    int cycles;

    if (((val & 0xFFFF'FF00) == 0xFFFF'FF00) || ((val & 0xFFFF'FF00) == 0))
    {
        cycles = 1;
    }
    else if (((val & 0xFFFF'0000) == 0xFFFF'0000) || ((val & 0xFFFF'0000) == 0))
    {
        cycles = 2;
    }
    else if (((val & 0xFF00'0000) == 0xFF00'0000) || ((val & 0xFF00'0000) == 0))
    {
        cycles = 3;
    }
    else
    {
        cycles = 4;
    }

    return cycles;
}
}  // namespace

int ARM7::ExecuteThumbSoftwareInterrupt(u16 const instruction)
{
    (void)instruction;
    u32 cpsr = reg_.GetCPSR();
    reg_.SetOperatingState(OperatingState::ARM);
    reg_.SetOperatingMode(OperatingMode::Supervisor);
    reg_.WriteRegister(LR_INDEX, reg_.GetPC() - 2);
    reg_.SetIrqDisabled(true);
    reg_.SetSPSR(cpsr);
    reg_.SetPC(SWI_VECTOR);
    flushPipeline_ = true;
    return 0;
}

int ARM7::ExecuteUnconditionalBranch(u16 const instruction)
{
    auto const flags = std::bit_cast<UnconditionalBranch::Flags>(instruction);
    i16 offset = SignExtend<i16, 11>(flags.Offset11 << 1);
    reg_.SetPC(reg_.GetPC() + offset);
    flushPipeline_ = true;
    return 0;
}

int ARM7::ExecuteConditionalBranch(u16 const instruction)
{
    auto const flags = std::bit_cast<ConditionalBranch::Flags>(instruction);

    if (!CheckArmCondition(flags.Cond))
    {
        return 0;
    }

    i16 offset = flags.SOffset8 << 1;
    offset = SignExtend<i16, 8>(offset);
    u32 const pc = reg_.GetPC() + offset;
    reg_.SetPC(pc);
    flushPipeline_ = true;
    return 0;
}

int ARM7::ExecuteMultipleLoadStore(u16 const instruction)
{
    auto const flags = std::bit_cast<MultipleLoadStore::Flags>(instruction);
    int cycles = 0;
    u8 regList = flags.Rlist;
    u32 addr = reg_.ReadRegister(flags.Rb);
    u32 wbAddr = addr;
    bool const emptyRlist = regList == 0;
    bool const rbInList = regList & (0x01 << flags.Rb);
    bool const rbFirstInList = rbInList && !flags.L && ((((0x01 << flags.Rb) - 1) & regList) == 0);

    if (!rbFirstInList)
    {
        wbAddr += (4 * std::popcount(regList));
    }

    if (flags.L)
    {
        u8 regIndex = 0;

        while (regList != 0)
        {
            if (regList & 0x01)
            {
                auto [val, readCycles] = ReadMemory_(addr, DataSize::WORD);
                cycles += readCycles;
                reg_.WriteRegister(regIndex, val);
                addr += 4;
            }

            ++regIndex;
            regList >>= 1;
        }

        if (emptyRlist)
        {
            auto [val, readCycles] = ReadMemory_(addr, DataSize::WORD);
            cycles += readCycles;
            reg_.SetPC(val);
            flushPipeline_ = true;
        }
    }
    else
    {
        u8 regIndex = 0;

        while (regList != 0)
        {
            if (regList & 0x01)
            {
                u32 val = reg_.ReadRegister(regIndex);

                if (!rbFirstInList && (regIndex == flags.Rb))
                {
                    val = wbAddr;
                }

                cycles += WriteMemory_(addr, val, DataSize::WORD);
                addr += 4;
            }

            ++regIndex;
            regList >>= 1;
        }

        if (emptyRlist)
        {
            u32 value = reg_.GetPC() + 2;
            cycles += WriteMemory_(addr, value, DataSize::WORD);
        }
    }

    if (emptyRlist)
    {
        wbAddr = reg_.ReadRegister(flags.Rb) + 0x40;
        reg_.WriteRegister(flags.Rb, wbAddr);
    }
    else if (!(rbInList && flags.L))
    {
        reg_.WriteRegister(flags.Rb, addr);
    }

    if (flags.L)
    {
        ++cycles;
    }

    return cycles;
}

int ARM7::ExecuteLongBranchWithLink(u16 const instruction)
{
    auto const flags = std::bit_cast<LongBranchWithLink::Flags>(instruction);

    if (!flags.H)
    {
        // Instruction 1
        i32 offset = flags.Offset << 12;
        offset = SignExtend<i32, 22>(offset);
        u32 lr = reg_.GetPC() + offset;
        reg_.WriteRegister(LR_INDEX, lr);
    }
    else
    {
        // Instruction 2
        u32 offset = flags.Offset << 1;
        u32 lr = (reg_.GetPC() - 2) | 0x01;
        u32 pc = reg_.ReadRegister(LR_INDEX) + offset;
        reg_.WriteRegister(LR_INDEX, lr);
        reg_.SetPC(pc);
        flushPipeline_ = true;
    }

    return 0;
}

int ARM7::ExecuteAddOffsetToStackPointer(u16 const instruction)
{
    auto const flags = std::bit_cast<AddOffsetToStackPointer::Flags>(instruction);
    u16 offset = flags.SWord7 << 2;
    u32 sp = reg_.ReadRegister(SP_INDEX);
    sp += flags.S ? -offset : offset;
    reg_.WriteRegister(SP_INDEX, sp);
    return 0;
}

int ARM7::ExecutePushPopRegisters(u16 const instruction)
{
    auto const flags = std::bit_cast<PushPopRegisters::Flags>(instruction);
    int cycles = 0;
    u8 regList = flags.Rlist;
    bool emptyRlist = (regList == 0) && !flags.R;
    u32 addr = reg_.ReadRegister(SP_INDEX);

    if (flags.L)
    {
        // POP
        u8 regIndex = 0;

        while (regList != 0)
        {
            if (regList & 0x01)
            {
                auto [val, readCycles] = ReadMemory_(addr, DataSize::WORD);
                cycles += readCycles;
                reg_.WriteRegister(regIndex, val);
                addr += 4;
            }

            ++regIndex;
            regList >>= 1;
        }

        if (flags.R || emptyRlist)
        {
            auto [val, readCycles] = ReadMemory_(addr, DataSize::WORD);
            cycles += readCycles;
            reg_.SetPC(val);
            addr += 4;
            flushPipeline_ = true;
        }
    }
    else
    {
        // PUSH
        if (flags.R)
        {
            addr -= 4;
            u32 val = reg_.ReadRegister(LR_INDEX);
            cycles += WriteMemory_(addr, val, DataSize::WORD);
        }
        else if (emptyRlist)
        {
            addr -= 4;
            u32 val = reg_.GetPC() + 2;
            cycles += WriteMemory_(addr, val, DataSize::WORD);
        }

        u8 regIndex = 7;

        while (regList != 0)
        {
            if (regList & 0x80)
            {
                addr -= 4;
                u32 value = reg_.ReadRegister(regIndex);
                cycles += WriteMemory_(addr, value, DataSize::WORD);
            }

            --regIndex;
            regList <<= 1;
        }
    }

    if (emptyRlist)
    {
        u32 sp = reg_.ReadRegister(SP_INDEX) + (flags.L ? 0x40 : -0x40);
        reg_.WriteRegister(SP_INDEX, sp);
    }
    else
    {
        reg_.WriteRegister(SP_INDEX, addr);
    }

    if (flags.L)
    {
        ++cycles;
    }

    return cycles;
}

int ARM7::ExecuteLoadStoreHalfword(u16 const instruction)
{
    auto const flags = std::bit_cast<LoadStoreHalfword::Flags>(instruction);
    int cycles = 0;
    u32 const addr = reg_.ReadRegister(flags.Rb) + (flags.Offset5 << 1);

    if (flags.L)
    {
        auto [val, readCycles] = ReadMemory_(addr, DataSize::HALFWORD);
        cycles += readCycles;

        if (addr & 0x01)
        {
            val = std::rotr(val, 8);
        }

        reg_.WriteRegister(flags.Rd, val);
        ++cycles;
    }
    else
    {
        u16 val = reg_.ReadRegister(flags.Rd);
        cycles += WriteMemory_(addr, val, DataSize::HALFWORD);
    }

    return cycles;
}

int ARM7::ExecuteSPRelativeLoadStore(u16 const instruction)
{
    auto const flags = std::bit_cast<SPRelativeLoadStore::Flags>(instruction);
    int cycles = 0;
    u32 addr = reg_.ReadRegister(SP_INDEX) + (flags.Word8 << 2);

    if (flags.L)
    {
        auto [val, readCycles] = ReadMemory_(addr, DataSize::WORD);
        cycles += readCycles;

        if (addr & 0x03)
        {
            val = std::rotr(val, (addr & 0x03) * 8);
        }

        reg_.WriteRegister(flags.Rd, val);
        ++cycles;
    }
    else
    {
        u32 val = reg_.ReadRegister(flags.Rd);
        cycles += WriteMemory_(addr, val, DataSize::WORD);
    }

    return cycles;
}

int ARM7::ExecuteLoadAddress(u16 const instruction)
{
    auto const flags = std::bit_cast<LoadAddress::Flags>(instruction);
    u16 const offset = flags.Word8 << 2;
    u32 addr;

    if (flags.SP)
    {
        addr = reg_.ReadRegister(SP_INDEX);
    }
    else
    {
        addr = reg_.GetPC() & 0xFFFF'FFFD;
    }

    addr += offset;
    reg_.WriteRegister(flags.Rd, addr);
    return 0;
}

int ARM7::ExecuteLoadStoreWithOffset(u16 const instruction)
{
    int cycles = 0;
    u32 addr;
    u8 Rd;
    DataSize length;
    bool load;

    if (LoadStoreWithImmOffset::IsInstanceOf(instruction))
    {
        auto const flags = std::bit_cast<LoadStoreWithImmOffset::Flags>(instruction);
        u8 offset = flags.B ? flags.Offset5 : (flags.Offset5 << 2);
        addr = reg_.ReadRegister(flags.Rb) + offset;
        length = flags.B ? DataSize::BYTE : DataSize::WORD;
        Rd = flags.Rd;
        load = flags.L;
    }
    else
    {
        auto const flags = std::bit_cast<LoadStoreWithRegOffset::Flags>(instruction);
        addr = reg_.ReadRegister(flags.Rb) + reg_.ReadRegister(flags.Ro);
        length = flags.B ? DataSize::BYTE : DataSize::WORD;
        Rd = flags.Rd;
        load = flags.L;
    }

    if (load)
    {
        auto [val, readCycles] = ReadMemory_(addr, length);
        cycles += readCycles;

        if ((length == DataSize::WORD) && (addr & 0x03))
        {
            val = std::rotr(val, (addr & 0x03) * 8);
        }

        reg_.WriteRegister(Rd, val);
        ++cycles;
    }
    else
    {
        u32 val = reg_.ReadRegister(Rd);
        cycles += WriteMemory_(addr, val, length);
    }

    return cycles;
}

int ARM7::ExecuteLoadStoreSignExtendedByteHalfword(u16 const instruction)
{
    auto const flags = std::bit_cast<LoadStoreSignExtendedByteHalfword::Flags>(instruction);
    int cycles = 0;
    u32 const addr = reg_.ReadRegister(flags.Rb) + reg_.ReadRegister(flags.Ro);
    bool load = true;
    bool h = flags.H;

    if (flags.S)
    {
        i32 val;
        int readCycles;

        if (h && (addr & 0x01))
        {
            // Convert LDRSH into LDRSB
            h = false;
        }

        if (h)
        {
            // LDSH
            std::tie(val, readCycles) = ReadMemory_(addr, DataSize::HALFWORD);
            val = SignExtend<i32, 15>(val);
        }
        else
        {
            // LDSB
            std::tie(val, readCycles) = ReadMemory_(addr, DataSize::BYTE);
            val = SignExtend<i32, 7>(val);
        }

        cycles += readCycles;
        reg_.WriteRegister(flags.Rd, val);
    }
    else
    {
        if (h)
        {
            // LDRH
            auto [val, readCycles] = ReadMemory_(addr, DataSize::HALFWORD);
            cycles += readCycles;

            if (addr & 0x01)
            {
                val = std::rotr(val, 8);
            }

            reg_.WriteRegister(flags.Rd, val);
        }
        else
        {
            // STRH
            load = false;
            u32 val = reg_.ReadRegister(flags.Rd);
            cycles += WriteMemory_(addr, val, DataSize::HALFWORD);
        }
    }

    if (load)
    {
        ++cycles;
    }

    return cycles;
}

int ARM7::ExecutePCRelativeLoad(u16 const instruction)
{
    auto const flags = std::bit_cast<PCRelativeLoad::Flags>(instruction);
    u32 addr = (reg_.GetPC() & 0xFFFF'FFFC) + (flags.Word8 << 2);
    auto [val, cycles] = ReadMemory_(addr, DataSize::WORD);

    if (addr & 0x03)
    {
        val = std::rotr(val, (addr & 0x03) * 8);
    }

    reg_.WriteRegister(flags.Rd, val);
    return cycles;
}

int ARM7::ExecuteHiRegisterOperationsBranchExchange(u16 const instruction)
{
    auto const flags = std::bit_cast<HiRegisterOperationsBranchExchange::Flags>(instruction);
    u8 Rd = flags.RdHd;
    u8 Rs = flags.RsHs;

    if (flags.H1)
    {
        Rd += 8;
    }

    if (flags.H2)
    {
        Rs += 8;
    }

    switch (flags.Op)
    {
        case 0b00:  // ADD
        {
            u32 result = reg_.ReadRegister(Rd) + reg_.ReadRegister(Rs);
            reg_.WriteRegister(Rd, result);
            flushPipeline_ = Rd == PC_INDEX;
            break;
        }
        case 0b01:  // CMP
        {
            u32 op1 = reg_.ReadRegister(Rd);
            u32 op2 = reg_.ReadRegister(Rs);
            u32 result = 0;

            auto [carry, overflow] = Sub32(op1, op2, result);

            reg_.SetNegative(result & U32_MSB);
            reg_.SetZero(result == 0);
            reg_.SetCarry(carry);
            reg_.SetOverflow(overflow);
            break;
        }
        case 0b10:  // MOV
            reg_.WriteRegister(Rd, reg_.ReadRegister(Rs));
            flushPipeline_ = Rd == PC_INDEX;
            break;
        case 0b11:  // BX
        {
            u32 pc = reg_.ReadRegister(Rs);
            flushPipeline_ = true;

            if (pc & 0x01)
            {
                reg_.SetOperatingState(OperatingState::THUMB);
            }
            else
            {
                reg_.SetOperatingState(OperatingState::ARM);
            }

            reg_.SetPC(pc);
            break;
        }
    }

    return 0;
}

int ARM7::ExecuteALUOperations(u16 const instruction)
{
    auto const flags = std::bit_cast<ALUOperations::Flags>(instruction);
    int cycles = 0;
    bool saveResult = true;
    bool updateCarry = true;
    bool updateOverflow = true;
    bool carry = reg_.IsCarry();
    bool overflow = reg_.IsOverflow();

    u32 op1 = reg_.ReadRegister(flags.Rd);
    u32 op2 = reg_.ReadRegister(flags.Rs);
    u32 result;

    switch (flags.Op)
    {
        case 0b0000:  // AND
            result = op1 & op2;
            updateCarry = false;
            updateOverflow = false;
            break;
        case 0b0001:  // EOR
            result = op1 ^ op2;
            updateCarry = false;
            updateOverflow = false;
            break;
        case 0b0010:  // LSL
        {
            op2 &= 0xFF;
            result = op1;
            updateOverflow = false;

            if (op2 > 32)
            {
                carry = false;
                result = 0;
            }
            else if (op2 == 32)
            {
                carry = (op1 & 0x01);
                result = 0;
            }
            else if (op2 != 0)
            {
                carry = op1 & (U32_MSB >> (op2 - 1));
                result <<= op2;
            }

            ++cycles;
            break;
        }
        case 0b0011:  // LSR
        {
            op2 &= U8_MAX;
            result = op1;
            updateOverflow = false;

            if (op2 > 32)
            {
                carry = false;
                result = 0;
            }
            else if (op2 == 32)
            {
                carry = op1 & U32_MSB;
                result = 0;
            }
            else if (op2 != 0)
            {
                carry = op1 & (0x01 << (op2 - 1));
                result >>= op2;
            }

            ++cycles;
            break;
        }
        case 0b0100:  // ASR
        {
            op2 &= U8_MAX;
            result = op1;
            updateOverflow = false;
            bool msbSet = op1 & U32_MSB;

            if (op2 >= 32)
            {
                carry = msbSet;
                result = msbSet ? U32_MAX : 0;
            }
            else if (op2 > 0)
            {
                carry = op1 & (0x01 << (op2 - 1));

                while (op2 > 0)
                {
                    result >>= 1;
                    result |= (msbSet ? U32_MSB : 0);
                    --op2;
                }
            }

            ++cycles;
            break;
        }
        case 0b0101:  // ADC
            std::tie(carry, overflow) = Add32(op1, op2, result, carry);
            break;
        case 0b0110:  // SBC
            std::tie(carry, overflow) = Sub32(op1, op2, result, carry);
            break;
        case 0b0111:  // ROR
        {
            op2 &= U8_MAX;
            result = op1;
            updateOverflow = false;

            if (op2 > 32)
            {
                op2 %= 32;
            }

            if (op2)
            {
                carry = op1 & (0x01 << (op2 - 1));
                result = std::rotr(result, op2);
            }

            ++cycles;
            break;
        }
        case 0b1000:  // TST
            result = op1 & op2;
            saveResult = false;
            updateCarry = false;
            updateOverflow = false;
            break;
        case 0b1001:  // NEG
            std::tie(carry, overflow) = Sub32(0, op2, result);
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
            updateCarry = false;
            updateOverflow = false;
            break;
        case 0b1101:  // MUL
            result = op1 * op2;
            updateOverflow = false;
            cycles += InternalMultiplyCycles(op1);
            break;
        case 0b1110:  // BIC
            result = op1 & ~op2;
            updateCarry = false;
            updateOverflow = false;
            break;
        case 0b1111:  // MVN
            result = ~op2;
            updateCarry = false;
            updateOverflow = false;
            break;
    }

    reg_.SetNegative(result & U32_MSB);
    reg_.SetZero(result == 0);

    if (updateCarry)
    {
        reg_.SetCarry(carry);
    }

    if (updateOverflow)
    {
        reg_.SetOverflow(overflow);
    }

    if (saveResult)
    {
        reg_.WriteRegister(flags.Rd, result);
    }

    return cycles;
}

int ARM7::ExecuteMoveCompareAddSubtractImmediate(u16 const instruction)
{
    auto const flags = std::bit_cast<MoveCompareAddSubtractImmediate::Flags>(instruction);
    bool carry = reg_.IsCarry();
    bool overflow = reg_.IsOverflow();
    bool saveResult = true;
    bool updateAllFlags = true;

    u32 const op1 = reg_.ReadRegister(flags.Rd);
    u32 const op2 = flags.Offset8;
    u32 result;

    switch (flags.Op)
    {
        case 0b00:  // MOV
            result = op2;
            updateAllFlags = false;
            break;
        case 0b01:  // CMP
            std::tie(carry, overflow) = Sub32(op1, op2, result);
            saveResult = false;
            break;
        case 0b10:  // ADD
            std::tie(carry, overflow) = Add32(op1, op2, result);
            break;
        case 0b11:  // SUB
            std::tie(carry, overflow) = Sub32(op1, op2, result);
            break;
    }

    reg_.SetNegative(result & U32_MSB);
    reg_.SetZero(result == 0);

    if (updateAllFlags)
    {
        reg_.SetCarry(carry);
        reg_.SetOverflow(overflow);
    }

    if (saveResult)
    {
        reg_.WriteRegister(flags.Rd, result);
    }

    return 0;
}

int ARM7::ExecuteAddSubtract(u16 const instruction)
{
    auto const flags = std::bit_cast<AddSubtract::Flags>(instruction);
    u32 const op1 = reg_.ReadRegister(flags.Rs);
    u32 const op2 = flags.I ? flags.RnOffset3 : reg_.ReadRegister(flags.RnOffset3);
    bool carry;
    bool overflow;
    u32 result;

    if (flags.Op)
    {
        std::tie(carry, overflow) = Sub32(op1, op2, result);
    }
    else
    {
        std::tie(carry, overflow) = Add32(op1, op2, result);
    }

    reg_.SetNegative(result & U32_MSB);
    reg_.SetZero(result == 0);
    reg_.SetCarry(carry);
    reg_.SetOverflow(overflow);
    reg_.WriteRegister(flags.Rd, result);
    return 0;
}

int ARM7::ExecuteMoveShiftedRegister(u16 const instruction)
{
    auto const flags = std::bit_cast<MoveShiftedRegister::Flags>(instruction);
    bool carry = reg_.IsCarry();
    u8 const shiftAmount = flags.Offset5;
    u32 result = reg_.ReadRegister(flags.Rs);

    switch (flags.Op)
    {
        case 0b00:  // LSL
            carry = (shiftAmount == 0) ? carry : (result & (U32_MSB >> (shiftAmount - 1)));
            result <<= shiftAmount;
            break;
        case 0b01:
            carry = (shiftAmount == 0) ? (result & U32_MSB) : (result & (0x01 << (shiftAmount - 1)));
            result = (shiftAmount == 0) ? 0 : (result >> shiftAmount);
            break;
        case 0b10:
        {
            bool msbSet = result & U32_MSB;

            if (shiftAmount == 0)
            {
                carry = msbSet;
                result = msbSet ? U32_MAX : 0;
            }
            else
            {
                carry = result & (0x01 << (shiftAmount - 1));

                for (u8 i = 0; i < shiftAmount; ++i)
                {
                    result >>= 1;
                    result |= (msbSet ? U32_MSB : 0);
                }
            }

            break;
        }
        default:
            break;
    }

    reg_.SetNegative(result & U32_MSB);
    reg_.SetZero(result == 0);
    reg_.SetCarry(carry);
    reg_.WriteRegister(flags.Rd, result);
    return 0;
}
}  // namespace arm
