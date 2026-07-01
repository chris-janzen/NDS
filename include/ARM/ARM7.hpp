#pragma once

#include <include/ARM/ArmRegisters.hpp>
#include <include/ARM/ArmTypes.hpp>
#include <include/Types.hpp>
#include <include/Utilties/CircularBuffer.hpp>
#include <include/Utilties/Functor.hpp>

namespace memory
{
class NDS7;
}

namespace arm
{
class ARM7
{
    using ReadCallback = MemberFunctor<std::pair<u32, int> (memory::NDS7::*)(u32, DataSize)>;
    using WriteCallback = MemberFunctor<int (memory::NDS7::*)(u32, u32, DataSize)>;

public:
    ARM7() = delete;
    ARM7(ARM7 const&) = delete;
    ARM7& operator=(ARM7 const&) = delete;
    ARM7(ARM7&&) = delete;
    ARM7& operator=(ARM7&&) = delete;

    ARM7(ReadCallback readCallback, WriteCallback writeCallback);
    int Step(bool irq, bool fiq);

private:
    void HandleIRQ();
    void HandleFIQ();

    bool CheckArmCondition(u8 condition) const;

    ///-----------------------------------------------------------------------------------------------------------------------------
    /// ARM instructions
    ///-----------------------------------------------------------------------------------------------------------------------------
    int DecodeAndExecuteARM(u32 instruction);

    int ExecuteBranchAndExchange(u32 instruction);
    int ExecuteBlockDataTransfer(u32 instruction);
    int ExecuteBranch(u32 instruction);
    int ExecuteArmSoftwareInterrupt(u32 instruction);
    int ExecuteUndefined(u32 instruction);
    int ExecuteSingleDataTransfer(u32 instruction);
    int ExecuteSingleDataSwap(u32 instruction);
    int ExecuteMultiply(u32 instruction);
    int ExecuteMultiplyLong(u32 instruction);
    int ExecuteHalfwordDataTransfer(u32 instruction);
    int ExecutePSRTransferMRS(u32 instruction);
    int ExecutePSRTransferMSR(u32 instruction);
    int ExecuteDataProcessing(u32 instruction);

    ///-----------------------------------------------------------------------------------------------------------------------------
    /// THUMB instructions
    ///-----------------------------------------------------------------------------------------------------------------------------
    int DecodeAndExecuteTHUMB(u16 instruction);

    int ExecuteThumbSoftwareInterrupt(u16 instruction);
    int ExecuteUnconditionalBranch(u16 instruction);
    int ExecuteConditionalBranch(u16 instruction);
    int ExecuteMultipleLoadStore(u16 instruction);
    int ExecuteLongBranchWithLink(u16 instruction);
    int ExecuteAddOffsetToStackPointer(u16 instruction);
    int ExecutePushPopRegisters(u16 instruction);
    int ExecuteLoadStoreHalfword(u16 instruction);
    int ExecuteSPRelativeLoadStore(u16 instruction);
    int ExecuteLoadAddress(u16 instruction);
    int ExecuteLoadStoreWithOffset(u16 instruction);
    int ExecuteLoadStoreSignExtendedByteHalfword(u16 instruction);
    int ExecutePCRelativeLoad(u16 instruction);
    int ExecuteHiRegisterOperationsBranchExchange(u16 instruction);
    int ExecuteALUOperations(u16 instruction);
    int ExecuteMoveCompareAddSubtractImmediate(u16 instruction);
    int ExecuteAddSubtract(u16 instruction);
    int ExecuteMoveShiftedRegister(u16 instruction);

    ///-----------------------------------------------------------------------------------------------------------------------------
    /// Mem R/W Callbacks
    ///-----------------------------------------------------------------------------------------------------------------------------
    ReadCallback ReadMemory_;
    WriteCallback WriteMemory_;

    ///-----------------------------------------------------------------------------------------------------------------------------
    /// CPU state
    ///-----------------------------------------------------------------------------------------------------------------------------
    Registers reg_;
    CircularBuffer<PrefetchedInstruction, 3> pipeline_;
    bool flushPipeline_;
};
}  // namespace arm
