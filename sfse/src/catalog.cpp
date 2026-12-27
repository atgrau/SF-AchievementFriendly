#include "catalog.h"

#include <charconv>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <utility>

namespace catalog
{
    namespace
    {
        // Just enough JSON for ContentCatalog.txt
        struct JsonValue
        {
            enum class Type { Null, Bool, Number, String, Array, Object };

            Type type{ Type::Null };
            bool boolean{};
            std::string string;
            std::vector<JsonValue> items;
            std::vector<std::pair<std::string, JsonValue>> members;

            const JsonValue* member(std::string_view key) const
            {
                for (const auto& [name, value] : members)
                {
                    if (name == key)
                        return &value;
                }

                return nullptr;
            }
        };

        class JsonParser
        {
        public:
            explicit JsonParser(std::string_view input)
                : input_(input)
            {
            }

            bool parse(JsonValue& out)
            {
                if (!value(out, 0))
                    return false;

                skipWhitespace();
                return pos_ == input_.size();
            }

        private:
            static constexpr int maxDepth = 64;

            std::string_view input_;
            size_t pos_{};

            void skipWhitespace()
            {
                while (pos_ < input_.size() && (input_[pos_] == ' ' || input_[pos_] == '\t' || input_[pos_] == '\r' || input_[pos_] == '\n'))
                    pos_++;
            }

            bool consume(char expected)
            {
                skipWhitespace();
                if (pos_ >= input_.size() || input_[pos_] != expected)
                    return false;

                pos_++;
                return true;
            }

            bool literal(std::string_view word)
            {
                if (input_.substr(pos_, word.size()) != word)
                    return false;

                pos_ += word.size();
                return true;
            }

            static void appendUtf8(std::string& out, uint32_t codePoint)
            {
                if (codePoint < 0x80)
                {
                    out += static_cast<char>(codePoint);
                }
                else if (codePoint < 0x800)
                {
                    out += static_cast<char>(0xC0 | (codePoint >> 6));
                    out += static_cast<char>(0x80 | (codePoint & 0x3F));
                }
                else if (codePoint < 0x10000)
                {
                    out += static_cast<char>(0xE0 | (codePoint >> 12));
                    out += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
                    out += static_cast<char>(0x80 | (codePoint & 0x3F));
                }
                else
                {
                    out += static_cast<char>(0xF0 | (codePoint >> 18));
                    out += static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F));
                    out += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
                    out += static_cast<char>(0x80 | (codePoint & 0x3F));
                }
            }

            bool hex4(uint32_t& out)
            {
                if (pos_ + 4 > input_.size())
                    return false;

                const auto digits = input_.substr(pos_, 4);
                const auto [end, failure] = std::from_chars(digits.data(), digits.data() + 4, out, 16);
                if (failure != std::errc{} || end != digits.data() + 4)
                    return false;

                pos_ += 4;
                return true;
            }

            bool readString(std::string& out)
            {
                if (!consume('"'))
                    return false;

                while (pos_ < input_.size())
                {
                    const char c = input_[pos_++];

                    if (c == '"')
                        return true;

                    if (c != '\\')
                    {
                        out += c;
                        continue;
                    }

                    if (pos_ >= input_.size())
                        return false;

                    switch (input_[pos_++])
                    {
                    case '"': out += '"'; break;
                    case '\\': out += '\\'; break;
                    case '/': out += '/'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    case 'u':
                    {
                        uint32_t codePoint{};
                        if (!hex4(codePoint))
                            return false;

                        // surrogate pair
                        if (codePoint >= 0xD800 && codePoint <= 0xDBFF && input_.substr(pos_, 2) == "\\u")
                        {
                            pos_ += 2;
                            uint32_t low{};
                            if (!hex4(low))
                                return false;

                            if (low >= 0xDC00 && low <= 0xDFFF)
                                codePoint = 0x10000 + ((codePoint - 0xD800) << 10) + (low - 0xDC00);
                        }

                        appendUtf8(out, codePoint);
                        break;
                    }
                    default:
                        return false;
                    }
                }

                return false;
            }

            bool value(JsonValue& out, int depth)
            {
                if (depth > maxDepth)
                    return false;

                skipWhitespace();
                if (pos_ >= input_.size())
                    return false;

                switch (input_[pos_])
                {
                case '{':
                {
                    pos_++;
                    out.type = JsonValue::Type::Object;

                    if (consume('}'))
                        return true;

                    do
                    {
                        std::string key;
                        if (!readString(key) || !consume(':'))
                            return false;

                        JsonValue member;
                        if (!value(member, depth + 1))
                            return false;

                        out.members.emplace_back(std::move(key), std::move(member));
                    } while (consume(','));

                    return consume('}');
                }
                case '[':
                {
                    pos_++;
                    out.type = JsonValue::Type::Array;

                    if (consume(']'))
                        return true;

                    do
                    {
                        JsonValue item;
                        if (!value(item, depth + 1))
                            return false;

                        out.items.push_back(std::move(item));
                    } while (consume(','));

                    return consume(']');
                }
                case '"':
                    out.type = JsonValue::Type::String;
                    return readString(out.string);
                case 't':
                    out.type = JsonValue::Type::Bool;
                    out.boolean = true;
                    return literal("true");
                case 'f':
                    out.type = JsonValue::Type::Bool;
                    out.boolean = false;
                    return literal("false");
                case 'n':
                    out.type = JsonValue::Type::Null;
                    return literal("null");
                default:
                {
                    // the value of numbers is never needed
                    const auto start = pos_;
                    while (pos_ < input_.size() && std::string_view("+-0123456789.eE").find(input_[pos_]) != std::string_view::npos)
                        pos_++;

                    out.type = JsonValue::Type::Number;
                    return pos_ > start;
                }
                }
            }
        };
    }

    std::optional<Files> parse(std::string_view content)
    {
        if (content.starts_with("\xEF\xBB\xBF"))
            content.remove_prefix(3);

        JsonValue root;
        if (!JsonParser(content).parse(root) || root.type != JsonValue::Type::Object)
            return std::nullopt;

        Files safe;
        for (const auto& [id, entry] : root.members)
        {
            const auto* mark = entry.member("AchievementSafe");
            const auto* files = entry.member("Files");
            if (!mark || mark->type != JsonValue::Type::Bool || !mark->boolean || !files || files->type != JsonValue::Type::Array)
                continue;

            for (const auto& file : files->items)
            {
                if (file.type == JsonValue::Type::String && !file.string.empty())
                    safe.push_back(file.string);
            }
        }
        return safe;
    }

    Files load(const std::filesystem::path& file)
    {
        std::ifstream in(file, std::ios::binary);
        const std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        return parse(content).value_or(Files{});
    }
}
