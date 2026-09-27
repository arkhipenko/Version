#pragma once

//  Minimal host stand-in for the Arduino String class: only what Version and the tests use.
//  Semantics follow the Arduino core (substring clamps, toInt uses atol, operator[] returns 0
//  past the end).

#include <stdlib.h>
#include <string.h>
#include <string>

class String {
    public:
        String() {}
        String(const char* c) : s(c ? c : "") {}
        String(char c) : s(1, c) {}
        String(int v) : s(std::to_string(v)) {}
        String(unsigned int v) : s(std::to_string(v)) {}
        String(long v) : s(std::to_string(v)) {}
        String(unsigned long v) : s(std::to_string(v)) {}

        unsigned int length() const { return (unsigned int) s.size(); }
        const char*  c_str() const { return s.c_str(); }
        char operator[](unsigned int i) const { return i < s.size() ? s[i] : 0; }

        String substring(unsigned int a) const { return substring(a, length()); }
        String substring(unsigned int a, unsigned int b) const {
            if ( a > b ) { unsigned int t = a; a = b; b = t; }
            if ( a >= s.size() ) return String();
            if ( b > s.size() ) b = (unsigned int) s.size();
            return String(s.substr(a, b - a).c_str());
        }
        int  indexOf(char c) const { size_t p = s.find(c); return p == std::string::npos ? -1 : (int) p; }
        long toInt() const { return atol(s.c_str()); }

        String& operator+=(const String& o) { s += o.s; return *this; }
        bool operator==(const String& o) const { return s == o.s; }
        bool operator==(const char* o) const { return s == (o ? o : ""); }
        bool operator!=(const char* o) const { return !(*this == o); }

    private:
        std::string s;
};
