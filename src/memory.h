#pragma once

// Low level access to the game executable loaded in this process.
// Every search covers the whole image of the main module and returns the first match.
namespace sfaf::memory
{
    // e.g. "Starfield.exe"
    std::string processName();

    // Offset of an address from the start of the executable, for the log
    uintptr_t offsetInProcess(const void* address);

    // IDA style signature: hex bytes separated by spaces, "?" or "??" for any byte
    uint8_t* findPattern(std::string_view signature);

    uint8_t* findBytes(const void* data, size_t size);

    // First "lea r64, [rip+disp32]" that loads the address of an occurrence of the given
    // bytes, trying each occurrence in order until one is referenced
    uint8_t* findReferenceTo(const void* data, size_t size);

    // Writes over code or read-only data, restoring the page protection afterwards
    bool write(void* address, const void* data, size_t size);

    // Read/write memory close enough to target to be reached with a 32-bit displacement
    void* allocateNear(const void* target, size_t size);
}
