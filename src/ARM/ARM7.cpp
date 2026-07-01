#include <include/ARM/ARM7.hpp>
#include <include/ARM/ArmTypes.hpp>
#include <include/Types.hpp>
#include <include/Utilties/Functor.hpp>
#include <include/ARM/ArmInstructions.hpp>
#include <include/ARM/ThumbInstructions.hpp>
#include <stdexcept>

namespace arm
{
ARM7::ARM7(ReadCallback readCallback, WriteCallback writeCallback) : ReadMemory_(readCallback), WriteMemory_(writeCallback) {}

int ARM7::Step(bool const irq, bool const fiq)
{
    int cycles = 0;

    // TODO: Handle FIQs
    (void)fiq;

    if (irq && !reg_.IsIrqDisabled() && (pipeline_.Size() == 2))
    {
        HandleIRQ();
    }

    bool const armState = reg_.InArmState();
    DataSize const dataSize = armState ? DataSize::WORD : DataSize::HALFWORD;

    // Fetch
    u32 const fetchedPC = reg_.GetPC();
    auto const [fetchedInstruction, fetchCycles] = ReadMemory_(fetchedPC, dataSize);
    pipeline_.Push({fetchedInstruction, fetchedPC});
    cycles += fetchCycles;

    // Decode and execute
    if (pipeline_.Full())
    {
        auto [undecodedInstruction, executedPC] = pipeline_.Pop();

        if (armState)
        {
            cycles += DecodeAndExecuteARM(undecodedInstruction);
        }
        else
        {
            cycles += DecodeAndExecuteTHUMB(undecodedInstruction);
        }
    }

    if (flushPipeline_)
    {
        pipeline_.Clear();
        flushPipeline_ = false;
    }
    else
    {
        reg_.AdvancePC();
    }

    return cycles;
}

void ARM7::HandleIRQ()
{
    u32 cpsr = reg_.GetCPSR();
    u32 lr = pipeline_.PeakTail().PC;
    lr += 4;

    reg_.SetOperatingMode(OperatingMode::IRQ);
    reg_.SetOperatingState(OperatingState::ARM);
    reg_.WriteRegister(LR_INDEX, lr);
    reg_.SetIrqDisabled(true);
    reg_.SetSPSR(cpsr);
    reg_.SetPC(IRQ_VECTOR);
    pipeline_.Clear();
}

void ARM7::HandleFIQ() {}

bool ARM7::CheckArmCondition(u8 condition) const
{
    switch (condition)
    {
        case 0:  // EQ
            return reg_.IsZero();
        case 1:  // NE
            return !reg_.IsZero();
        case 2:  // CS
            return reg_.IsCarry();
        case 3:  // CC
            return !reg_.IsCarry();
        case 4:  // MI
            return reg_.IsNegative();
        case 5:  // PL
            return !reg_.IsNegative();
        case 6:  // VS
            return reg_.IsOverflow();
        case 7:  // VC
            return !reg_.IsOverflow();
        case 8:  // HI
            return reg_.IsCarry() && !reg_.IsZero();
        case 9:  // LS
            return !reg_.IsCarry() || reg_.IsZero();
        case 10:  // GE
            return reg_.IsNegative() == reg_.IsOverflow();
        case 11:  // LT
            return reg_.IsNegative() != reg_.IsOverflow();
        case 12:  // GT
            return !reg_.IsZero() && (reg_.IsNegative() == reg_.IsOverflow());
        case 13:  // LE
            return reg_.IsZero() || (reg_.IsNegative() != reg_.IsOverflow());
        case 14:  // AL
            return true;
        default:
            throw std::runtime_error("Illegal ARM condition code");
    }

    return true;
}

int ARM7::DecodeAndExecuteARM(u32 instruction)
{
    u8 conditionCode = (instruction & 0xF000'0000) >> 28;
    bool conditionMet = (conditionCode == 0x0E) || CheckArmCondition(conditionCode);

    if (!conditionMet)
    {
        return 0;
    }

    if (BranchAndExchange::IsInstanceOf(instruction))
    {
        return ExecuteBranchAndExchange(instruction);
    }
    else if (BlockDataTransfer::IsInstanceOf(instruction))
    {
        return ExecuteBlockDataTransfer(instruction);
    }
    else if (Branch::IsInstanceOf(instruction))
    {
        return ExecuteBranch(instruction);
    }
    else if (SoftwareInterrupt_ARM::IsInstanceOf(instruction))
    {
        return ExecuteArmSoftwareInterrupt(instruction);
    }
    else if (Undefined::IsInstanceOf(instruction))
    {
        return ExecuteUndefined(instruction);
    }
    else if (SingleDataTransfer::IsInstanceOf(instruction))
    {
        return ExecuteSingleDataTransfer(instruction);
    }
    else if (SingleDataSwap::IsInstanceOf(instruction))
    {
        return ExecuteSingleDataSwap(instruction);
    }
    else if (Multiply::IsInstanceOf(instruction))
    {
        return ExecuteMultiply(instruction);
    }
    else if (MultiplyLong::IsInstanceOf(instruction))
    {
        return ExecuteMultiplyLong(instruction);
    }
    else if (HalfwordDataTransferRegOffset::IsInstanceOf(instruction))
    {
        return ExecuteHalfwordDataTransfer(instruction);
    }
    else if (HalfwordDataTransferImmOffset::IsInstanceOf(instruction))
    {
        return ExecuteHalfwordDataTransfer(instruction);
    }
    else if (PSRTransferMRS::IsInstanceOf(instruction))
    {
        return ExecutePSRTransferMRS(instruction);
    }
    else if (PSRTransferMSR::IsInstanceOf(instruction))
    {
        return ExecutePSRTransferMSR(instruction);
    }
    else if (DataProcessing::IsInstanceOf(instruction))
    {
        return ExecuteDataProcessing(instruction);
    }
    else
    {
        throw std::runtime_error("Unable to decode ARM instruction");
    }
}

int ARM7::DecodeAndExecuteTHUMB(u16 instruction)
{
    if (SoftwareInterrupt_THUMB::IsInstanceOf(instruction))
    {
        return ExecuteThumbSoftwareInterrupt(instruction);
    }
    else if (UnconditionalBranch::IsInstanceOf(instruction))
    {
        return ExecuteUnconditionalBranch(instruction);
    }
    else if (ConditionalBranch::IsInstanceOf(instruction))
    {
        return ExecuteConditionalBranch(instruction);
    }
    else if (MultipleLoadStore::IsInstanceOf(instruction))
    {
        return ExecuteMultipleLoadStore(instruction);
    }
    else if (LongBranchWithLink::IsInstanceOf(instruction))
    {
        return ExecuteLongBranchWithLink(instruction);
    }
    else if (AddOffsetToStackPointer::IsInstanceOf(instruction))
    {
        return ExecuteAddOffsetToStackPointer(instruction);
    }
    else if (PushPopRegisters::IsInstanceOf(instruction))
    {
        return ExecutePushPopRegisters(instruction);
    }
    else if (LoadStoreHalfword::IsInstanceOf(instruction))
    {
        return ExecuteLoadStoreHalfword(instruction);
    }
    else if (SPRelativeLoadStore::IsInstanceOf(instruction))
    {
        return ExecuteSPRelativeLoadStore(instruction);
    }
    else if (LoadAddress::IsInstanceOf(instruction))
    {
        return ExecuteLoadAddress(instruction);
    }
    else if (LoadStoreWithImmOffset::IsInstanceOf(instruction))
    {
        return ExecuteLoadStoreWithOffset(instruction);
    }
    else if (LoadStoreWithRegOffset::IsInstanceOf(instruction))
    {
        return ExecuteLoadStoreWithOffset(instruction);
    }
    else if (LoadStoreSignExtendedByteHalfword::IsInstanceOf(instruction))
    {
        return ExecuteLoadStoreSignExtendedByteHalfword(instruction);
    }
    else if (PCRelativeLoad::IsInstanceOf(instruction))
    {
        return ExecutePCRelativeLoad(instruction);
    }
    else if (HiRegisterOperationsBranchExchange::IsInstanceOf(instruction))
    {
        return ExecuteHiRegisterOperationsBranchExchange(instruction);
    }
    else if (ALUOperations::IsInstanceOf(instruction))
    {
        return ExecuteALUOperations(instruction);
    }
    else if (MoveCompareAddSubtractImmediate::IsInstanceOf(instruction))
    {
        return ExecuteMoveCompareAddSubtractImmediate(instruction);
    }
    else if (AddSubtract::IsInstanceOf(instruction))
    {
        return ExecuteAddSubtract(instruction);
    }
    else if (MoveShiftedRegister::IsInstanceOf(instruction))
    {
        return ExecuteMoveShiftedRegister(instruction);
    }
    else
    {
        throw std::runtime_error("Unable to decode THUMB instruction");
    }
}
}  // namespace arm
