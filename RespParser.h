
#pragma once
#include "RespValue.h"
#include <string>
#include <optional>
#include <iostream>

class RespParser
{
public:
    struct ParseResult
    {
        RespValue value;
        size_t consumed;
    };

    std::optional<ParseResult> parse(std::string_view buffer)
    {
        const char *ptr = buffer.data();
        const char *end = buffer.data() + buffer.size();

        return parseInternal(ptr, end);
    }

private:
   std::optional<ParseResult> parseInternal(const char* ptr, const char* end) {
        if (ptr >= end) return std::nullopt;

        char type = *ptr;
        switch (type) {
            case '+': return parseSimpleString(ptr, end);
            case '-': return parseError(ptr, end);
            case ':': return parseInteger(ptr, end);
            case '$': return parseBulkString(ptr, end);
            case '*': return parseArray(ptr, end);
            default: return std::nullopt;
        }
    }
    // 查找 \r\n
    const char *findCRLF(const char *start, const char *end)
    {
        for (const char *p = start; p < end - 1; ++p)
        {
            if (*p == '\r' && *(p + 1) == '\n')
            {
                return p;
            }
        }
        return nullptr;
    }
    // 解析长整型数字，返回值和长度
    std::pair<long long, size_t> parseLong(const char* start, const char* end) {
        const char* crlf = findCRLF(start, end);
        if (!crlf) return {0, 0};

        long long val = 0;
        long long sign = 1;
        const char* p = start;
        
        // 处理负号
        if (p < crlf && *p == '-') {
            sign = -1;
            p++;
        }

        for (; p < crlf; ++p) {
            if (*p < '0' || *p > '9') return {0, 0}; // 非法字符
            val = val * 10 + (*p - '0');
        }

        return {val * sign, static_cast<size_t>(crlf - start + 2)};
    }
    // +OK\r\n
    std::optional<ParseResult> parseSimpleString(const char* start, const char* end)
    {
        const char* crlf = findCRLF(start + 1, end);
        if (!crlf) return std::nullopt;

        RespValue val(RespValue::Type::SIMPLE_STRING);
        val.bulk_str = std::string_view(start + 1, crlf - (start + 1));
        
        return ParseResult{val, static_cast<size_t>(crlf - start + 2)};
    }

    // -ERR message\r\n
std::optional<ParseResult> parseError(const char* start, const char* end) {
        auto res = parseSimpleString(start, end);
        if (res) res->value.type = RespValue::Type::ERROR;
        return res;
    }

    // :1000\r\n
std::optional<ParseResult> parseInteger(const char* start, const char* end) {
        auto [num, len] = parseLong(start + 1, end);
        if (len == 0) return std::nullopt;

        RespValue val(RespValue::Type::INTEGER);
        val.integer = num;
        return ParseResult{val, len + 1}; // +1 跳过 ':'
    }

    // $5\r\nhello\r\n  $-1\r\n
    std::optional<ParseResult> parseBulkString(const char* start, const char* end) {
        // 解析长度 $5\r\n
        auto [len, headerLen] = parseLong(start + 1, end);
        if (headerLen == 0) return std::nullopt;

        if (len == -1) { 
            return ParseResult{RespValue(RespValue::Type::NULL_VAL), headerLen + 1};
        }

        size_t totalLen = 1 + headerLen + len + 2;
        if (static_cast<size_t>(end - start) < totalLen) return std::nullopt;

        RespValue val(RespValue::Type::BULK_STRING);
        val.bulk_str = std::string_view(start + 1 + headerLen, len);

        return ParseResult{val, totalLen};
    }

    // *2\r\n$3\r\nSET\r\n$3\r\nkey\r\n *-1\r\n
    std::optional<ParseResult> parseArray(const char* start, const char* end) {
        // 解析数组长度 *2\r\n
        auto [count, headerLen] = parseLong(start + 1, end);
        if (headerLen == 0) return std::nullopt;

        if (count == -1) {
            return ParseResult{RespValue(RespValue::Type::NULL_VAL), headerLen + 1};
        }

        RespValue val(RespValue::Type::ARRAY);
        val.array.reserve(count);
        
        size_t currentOffset = 1 + headerLen;

        for (int i = 0; i < count; ++i) {
            // 递归解析每个元素
            auto elemRes = parseInternal(start + currentOffset, end);
            if (!elemRes) return std::nullopt; // 只要有一个元素不完整，整个都不完整

            val.array.push_back(std::move(elemRes->value));
            currentOffset += elemRes->consumed;
        }

        return ParseResult{val, currentOffset};
    }
};