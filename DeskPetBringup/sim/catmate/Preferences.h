#pragma once
#include <cassert>
#include <cstring>
#include <map>
#include <string>
#include <vector>
class Preferences {
public:
    inline static std::map<std::string, std::vector<uint8_t>> values;
    bool begin(const char* name, bool) { assert(!strcmp(name,"catmate")); return true; }
    size_t getBytesLength(const char* key) { return values[key].size(); }
    size_t getBytes(const char* key, void* dest, size_t n) {
        if (values[key].size()!=n) return 0;
        memcpy(dest, values[key].data(), n);
        return n;
    }
    size_t putBytes(const char* key, const void* data, size_t n) {
        auto p = static_cast<const uint8_t*>(data);
        values[key].assign(p,p+n);
        return n;
    }
    uint32_t getUInt(const char* key, uint32_t value) { getBytes(key,&value,sizeof value);return value; }
    size_t putUInt(const char* key, uint32_t value) { return putBytes(key,&value,sizeof value); }
};
