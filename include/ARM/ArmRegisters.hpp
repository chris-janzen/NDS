#pragma once

#include <include/ARM/ArmTypes.hpp>
#include <include/Types.hpp>
#include <array>
#include <bit>

namespace arm
{
class Registers
{
public:
    Registers();

    Registers(Registers const&) = delete;
    Registers& operator=(Registers const&) = delete;
    Registers(Registers&&) = delete;
    Registers& operator=(Registers&&) = delete;

    ///-----------------------------------------------------------------------------------------------------------------------------
    /// Register R/W
    ///-----------------------------------------------------------------------------------------------------------------------------

    u32 ReadRegister(u8 index) const { return gpRegisters_[index]; }
    u32 ReadRegister(u8 index, OperatingMode mode) const;

    void WriteRegister(u8 index, u32 val);
    void WriteRegister(u8 index, u32 val, OperatingMode mode);

    u32 GetPC() const { return gpRegisters_[PC_INDEX]; }
    void SetPC(u32 val) { WriteRegister(PC_INDEX, val); }
    void AdvancePC() { gpRegisters_[PC_INDEX] += InArmState() ? 4 : 2; }

    ///-----------------------------------------------------------------------------------------------------------------------------
    /// Operating mode/state
    ///-----------------------------------------------------------------------------------------------------------------------------

    OperatingMode GetOperatingMode() const { return OperatingMode{cpsr_.Mode}; }
    void SetOperatingMode(OperatingMode mode);

    OperatingState GetOperatingState() const { return OperatingState{cpsr_.T}; }
    void SetOperatingState(OperatingState state) { cpsr_.T = static_cast<u32>(state); }

    bool InArmState() const { return GetOperatingState() == OperatingState::ARM; }
    bool InThumbState() const { return GetOperatingState() == OperatingState::THUMB; }

    ///-----------------------------------------------------------------------------------------------------------------------------
    /// CPSR Flags
    ///-----------------------------------------------------------------------------------------------------------------------------

    bool IsNegative() const { return cpsr_.N; }
    void SetNegative(bool state) { cpsr_.N = state; }

    bool IsZero() const { return cpsr_.Z; }
    void SetZero(bool state) { cpsr_.Z = state; }

    bool IsCarry() const { return cpsr_.C; }
    void SetCarry(bool state) { cpsr_.C = state; }

    bool IsOverflow() const { return cpsr_.V; }
    void SetOverflow(bool state) { cpsr_.V = state; }

    bool IsIrqDisabled() const { return cpsr_.I; }
    void SetIrqDisabled(bool state) { cpsr_.I = state; }

    bool IsFiqDisabled() const { return cpsr_.F; }
    void SetFiqDisabled(bool state) { cpsr_.F = state; }

    ///-----------------------------------------------------------------------------------------------------------------------------
    /// CPSR/SPSR
    ///-----------------------------------------------------------------------------------------------------------------------------

    u32 GetCPSR() const { return std::bit_cast<u32>(cpsr_); }
    void SetCPSR(u32 val);

    u32 GetSPSR() const { return std::bit_cast<u32>(spsr_); }
    void SetSPSR(u32 val) { spsr_ = std::bit_cast<ProgramStatusRegister>(val); }

    void LoadSPSR() { SetCPSR(std::bit_cast<u32>(spsr_)); }

private:
    ///-----------------------------------------------------------------------------------------------------------------------------
    /// Program status registers
    ///-----------------------------------------------------------------------------------------------------------------------------
    struct ProgramStatusRegister
    {
        u32 Mode : 5;
        u32 T : 1;
        u32 F : 1;
        u32 I : 1;
        u32 : 20;
        u32 V : 1;
        u32 C : 1;
        u32 Z : 1;
        u32 N : 1;
    };

    ProgramStatusRegister cpsr_;
    ProgramStatusRegister spsr_;

    ///-----------------------------------------------------------------------------------------------------------------------------
    /// General purpose registers
    ///-----------------------------------------------------------------------------------------------------------------------------
    std::array<u32, 16> gpRegisters_;
    std::array<u32, 8> fiqRegisters_;  // R8_fiq - R14_fiq, SPSR_fiq
    std::array<u32, 3> svcRegisters_;  // R13_svc - R14_svc, SPSR_svc
    std::array<u32, 3> abtRegisters_;  // R13_abt - R14_abt, SPSR_abt
    std::array<u32, 3> irqRegisters_;  // R13_irq - R14_irq, SPSR_irq
    std::array<u32, 3> undRegisters_;  // R13_und - R14_und, SPSR_und
};
}  // namespace arm
