#pragma once

namespace sfaf
{
    struct Signature
    {
        const char* pattern;
        ptrdiff_t offset{};
    };

    // Overwrites a few bytes of game code. The code is located with the first signature
    // that matches (there can be one per game store build).
    class CodePatch
    {
    public:
        CodePatch(const char* name, std::initializer_list<Signature> signatures, std::vector<uint8_t> bytes);

        bool found() const { return address_ != nullptr; }
        bool apply();

    private:
        const char* name_;
        uint8_t* address_{};
        std::vector<uint8_t> bytes_;
    };

    // Shows our own text in place of one of the game's strings. The string itself is left
    // untouched: the "lea reg, [string]" instruction that loads it is pointed to a buffer
    // of ours instead.
    class TextPatch
    {
    public:
        // 8-bit string
        TextPatch(const char* name, std::string_view original);
        // UTF-16 string
        TextPatch(const char* name, std::wstring_view original);

        bool found() const { return instruction_ != nullptr; }

        // text is UTF-8; it is converted for UTF-16 strings and cut at 1023 characters
        bool apply(std::string_view text);

    private:
        const char* name_;
        uint8_t* instruction_{};
        bool wide_{};
    };
}
