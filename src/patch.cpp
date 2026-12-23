#include "pch.h"
#include "patch.h"
#include "log.h"
#include "memory.h"
#include "text.h"

namespace sfaf
{
    namespace
    {
        void logFound(const char* name, const void* address)
        {
            logger::info("[Parche] Encontrado \"%s\" -> %s+%08llX", name, memory::processName().c_str(),
                static_cast<unsigned long long>(memory::offsetInProcess(address)));
        }
    }

    CodePatch::CodePatch(const char* name, std::initializer_list<Signature> signatures, std::vector<uint8_t> bytes)
        : name_(name), bytes_(std::move(bytes))
    {
        for (const auto& signature : signatures)
        {
            if (auto* match = memory::findPattern(signature.pattern))
            {
                address_ = match + signature.offset;
                logFound(name_, address_);
                return;
            }
        }

        logger::error("[Parche] No encontrado \"%s\"", name_);
    }

    bool CodePatch::apply()
    {
        if (!address_ || !memory::write(address_, bytes_.data(), bytes_.size()))
        {
            logger::error("[Parche] No se pudo aplicar \"%s\"", name_);
            return false;
        }

        logger::info("[Parche] Aplicado \"%s\"", name_);
        return true;
    }

    TextPatch::TextPatch(const char* name, std::string_view original)
        : name_(name), wide_(false)
    {
        instruction_ = memory::findReferenceTo(original.data(), original.size());

        if (instruction_)
            logFound(name_, instruction_);
        else
            logger::error("[Parche] No encontrado \"%s\"", name_);
    }

    TextPatch::TextPatch(const char* name, std::wstring_view original)
        : name_(name), wide_(true)
    {
        instruction_ = memory::findReferenceTo(original.data(), original.size() * sizeof(wchar_t));

        if (instruction_)
            logFound(name_, instruction_);
        else
            logger::error("[Parche] No encontrado \"%s\"", name_);
    }

    bool TextPatch::apply(std::string_view text)
    {
        constexpr size_t capacity = 1024; // characters, terminator included
        constexpr size_t leaSize = 7;
        constexpr size_t displacementOffset = 3;

        if (!instruction_)
            return false;

        // zero filled, so whatever is copied stays terminated
        std::vector<uint8_t> buffer;
        if (wide_)
        {
            const auto wide = text::widen(text);
            const size_t length = std::min(wide.size(), capacity - 1);
            buffer.resize(capacity * sizeof(wchar_t));
            std::memcpy(buffer.data(), wide.data(), length * sizeof(wchar_t));
        }
        else
        {
            const size_t length = std::min(text.size(), capacity - 1);
            buffer.resize(capacity);
            std::memcpy(buffer.data(), text.data(), length);
        }

        void* storage = memory::allocateNear(instruction_, buffer.size());
        if (!storage)
        {
            logger::error("[Parche] Sin memoria cercana para \"%s\"", name_);
            return false;
        }

        std::memcpy(storage, buffer.data(), buffer.size());

        const auto distance = reinterpret_cast<intptr_t>(storage) - reinterpret_cast<intptr_t>(instruction_ + leaSize);
        if (distance < INT32_MIN || distance > INT32_MAX)
        {
            VirtualFree(storage, 0, MEM_RELEASE);
            logger::error("[Parche] Memoria fuera de alcance para \"%s\"", name_);
            return false;
        }

        const auto displacement = static_cast<int32_t>(distance);
        if (!memory::write(instruction_ + displacementOffset, &displacement, sizeof(displacement)))
        {
            VirtualFree(storage, 0, MEM_RELEASE);
            logger::error("[Parche] No se pudo aplicar \"%s\"", name_);
            return false;
        }

        logger::info("[Parche] Aplicado \"%s\"", name_);
        return true;
    }
}
