#pragma once
#include <string>
#include <vector>
#include <stdexcept>

// RESP 数据
struct RespValue {
public:
    //*3\r\n$3\r\nSET\r\n$3\r\nkey\r\n$5\r\nvalue\r\n
    //SET key value
    enum class Type {
        SIMPLE_STRING, // +OK\r\n
        ERROR,         // -ERR\r\n
        INTEGER,       // :1000\r\n
        BULK_STRING,   // $5\r\nhello\r\n
        ARRAY,         // *2\r\n$3\r\nSET\r\n...
        NULL_VAL       // $-1\r\n (Null Bulk String) 或 *-1\r\n (Null Array)
    };

    Type type;
    std::string_view bulk_str; 
    long long integer;    
    std::vector<RespValue> array; 

    RespValue(Type t = Type::NULL_VAL) : type(t), integer(0) {}

    // 辅助函数，用于调试
   std::string toString() const {
        switch(type) {
            case Type::SIMPLE_STRING: return "(Simple)" + std::string(bulk_str);
            case Type::ERROR:         return "(Error)" + std::string(bulk_str);
            case Type::INTEGER:       return "(Int)" + std::to_string(integer);
            case Type::BULK_STRING:   return "(Bulk)" + std::string(bulk_str);
            case Type::NULL_VAL:      return "(Null)";
            case Type::ARRAY: {
                std::string out = "(Array)[\n";
                for(const auto& item : array) {
                    out += "  " + item.toString() + "\n";
                }
                out += "]";
                return out;
            }
        }
        return "(Unknown)";
    }
};