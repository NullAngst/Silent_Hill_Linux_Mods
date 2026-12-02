// Thin wrapper over MinHook plus the small jump and call patches most game
// hooks need.
//
// Rule for every plugin in this repo: all hooks are created and applied once,
// from InitializeASI(), before the game loop runs. Nothing patches code later
// while the game is running.
//
// MinHook freezes the other threads of the process while it writes a jump.
// Applying everything in one batch (apply()) means that happens exactly once,
// at load time, when only startup threads exist. The plain patch helpers below
// never suspend anything.
#pragma once

#include <windows.h>
#include <cstdint>
#include <cstddef>
#include <initializer_list>

namespace hook
{
    // Call once before create(). Safe to call more than once.
    bool init();

    // Queues an inline hook on target. *original receives the trampoline that
    // calls the unhooked function. Nothing is written to target until apply().
    bool create(void* target, void* detour, void** original);

    template<class T>
    bool create(void* target, T* detour, T** original)
    {
        return create(target, reinterpret_cast<void*>(detour), reinterpret_cast<void**>(original));
    }

    // Writes every queued hook in one pass.
    bool apply();

    // Overwrites size bytes at address, restoring the page protection after.
    bool write(void* address, const void* data, size_t size);

    // Writes E8 rel32 (call) or E9 rel32 (jmp) at address.
    bool write_call(void* address, const void* destination);
    bool write_jump(void* address, const void* destination);

    // For an E8 or E9 at address, returns where it goes. nullptr otherwise.
    void* branch_target(const void* address);

    // Reads a 32-bit value at address, with a readability check.
    bool read_u32(const void* address, uint32_t& out);

    // The import address table slot module uses for dll!function, or for
    // dll's export number ordinal when function is nullptr. dll is matched
    // without case. nullptr when the module does not import it.
    void** iat_slot(HMODULE module, const char* dll, const char* function, unsigned ordinal = 0);

    // Points an import slot somewhere else. *original gets the old target.
    bool patch_slot(void** slot, void* replacement, void** original = nullptr);

    // The general registers as pushad leaves them on the stack. A callback
    // may change any of them except esp; the change takes effect when the
    // stub returns to the game.
    struct Regs
    {
        uint32_t edi, esi, ebp, esp, ebx, edx, ecx, eax;
    };

    // A patch in the middle of game code: the bytes [at, at + length) are
    // replaced by a jump to a stub built here, and the stub jumps back to
    // at + length when it ends. length must cover whole instructions, at
    // least 5 bytes.
    //
    //   Stub s(at, 6);
    //   s.call(&callback);      // void __cdecl callback(Regs*), all registers and flags kept
    //   s.original();           // the replaced instructions, as they were
    //   s.finish();             // jump back, then write the jump into the game
    //
    // original() only copies instructions that do not depend on where they
    // are, with one exception: a 5-byte call or jump (E8/E9) at the very
    // start or alone in the range is re-aimed. Anything else relative is
    // refused, and finish() then fails without touching the game.
    class Stub
    {
    public:
        Stub(void* at, size_t length);
        Stub& call(void(__cdecl* callback)(Regs*));
        Stub& raw(std::initializer_list<uint8_t> bytes);
        Stub& raw_address(std::initializer_list<uint8_t> opcode, const void* address);  // opcode then a 32-bit absolute operand
        Stub& call_to(const void* target);  // E8 to target
        Stub& original();
        bool finish();

    private:
        void emit(uint8_t b);
        void emit32(uint32_t v);
        uint8_t* at_;
        size_t length_;
        uint8_t* code_ = nullptr;
        size_t used_ = 0;
        bool ok_ = true;
    };
}
