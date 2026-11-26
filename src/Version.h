#pragma once

/**
 * @file Version.h
 * @author Anatoli Arkhipenko
 * @brief Compact firmware version for embedded devices: TYPE.VARIANT.PATCH[-TAG]
 *
 * The version is a restricted form of semantic versioning:
 *   TYPE    (major, 0-255)   - product type or generation. Different types are never compatible.
 *   VARIANT (minor, 0-255)   - hardware variant of that type. Generally incompatible, because
 *                              variants use different pins, sensors, etc.
 *   PATCH   (patch, 0-65535) - release number within TYPE.VARIANT. Higher is newer.
 *   TAG     (optional text)  - label such as "rc9". Informational only: it is ignored by every
 *                              comparison and is lost in the hex and number forms.
 *
 * Forms of the same version 4.1.70-rc9:
 *   string  "4.1.70-rc9"   toString(buf, size, true)
 *   hex     "04010046"     toHexString(buf, size)    TT VV PPPP, lower case
 *   number  0x04010046     number()                  TYPE << 24 | VARIANT << 16 | PATCH
 *
 * The API uses char arrays and never allocates. The Arduino String overloads of version 1.x
 * are available only when VERSION_STRING_API is defined (preferably as a build flag).
 *
 * Copyright (c) 2023-2026, Anatoli Arkhipenko. BSD 3-Clause license, see LICENSE.txt.
 */

#include <stddef.h>
#include <stdint.h>

#if defined(VERSION_STRING_API)
#include <WString.h>
#endif

#define VERSION_LIBRARY_VERSION_STRING  "2.0.1"
#define VERSION_LIBRARY_VERSION         20001   // major * 10000 + minor * 100 + patch

#define VERSION_TAG_LEN     32
#define VERSION_TYPE_LEN    VERSION_TAG_LEN     // deprecated: use VERSION_TAG_LEN

//  Buffer sizes for toString() and toHexString(), terminating NUL included.
#define VERSION_STRING_SIZE (14 + VERSION_TAG_LEN + 1)     // "255.255.65535" + "-" + tag + NUL
#define VERSION_HEX_SIZE    9                              // "ffffffff" + NUL

//  Packed number() of TYPE.VARIANT.PATCH as a constant expression. Fields are masked to 8, 8
//  and 16 bits, the same as the constructor's parameter types.
#define VERSION_NUMBER(type, variant, patch) \
    ( ((uint32_t) ((type) & 0xFFu) << 24) | ((uint32_t) ((variant) & 0xFFu) << 16) | (uint32_t) ((patch) & 0xFFFFu) )

typedef enum {
    VERSION_HEX,        // exactly 8 hex digits: "04010046"
    VERSION_STRING,     // dotted: "4.1.70", "v4.1.70-rc9"
    VERSION_AUTO        // dotted if the text contains '.', hex otherwise
} versionStringType_t;

typedef enum versionCompatibilityOption_t {
    VERSION_COMP_NONE,              // always compatible
    VERSION_COMP_MAJOR_ONLY,        // same type
    VERSION_COMP_MINOR_ONLY,        // same variant, any type (legacy, rarely meaningful)
    VERSION_COMP_MAJOR_MINOR,       // same type and variant

    VERSION_COMP_ANY          = VERSION_COMP_NONE,
    VERSION_COMP_TYPE         = VERSION_COMP_MAJOR_ONLY,
    VERSION_COMP_TYPE_VARIANT = VERSION_COMP_MAJOR_MINOR
} versionCompatibilityOption_t;

typedef enum {
    VERSION_REPLACE_NEWER,          // offered must be newer than current
    VERSION_REPLACE_NOT_OLDER,      // same or newer: reinstall allowed
    VERSION_REPLACE_ANY             // any: downgrade allowed
} versionReplacePolicy_t;

class Version {
    public:
        Version();                                      // invalid 0.0.0
        explicit Version(uint32_t number);              // from number(), always valid
        Version(uint8_t major, uint8_t minor, uint16_t patch, const char* tag = NULL);
        Version(const char* text, versionStringType_t format = VERSION_AUTO);
        Version(const char* text, size_t len, versionStringType_t format = VERSION_AUTO);   // stops at len or NUL

        const char* toString(char* buf, size_t size, bool withTag = false) const;   // returns buf
        const char* toHexString(char* buf, size_t size) const;                      // returns buf
        uint32_t    number() const;

        int         compare(const Version& v) const;        // -1, 0, 1 by type, variant, patch
        int         comparePatch(const Version& v) const;   // -1, 0, 1 by patch only
        bool        compatible(const Version& v, versionCompatibilityOption_t option = VERSION_COMP_MAJOR_MINOR) const;
        bool        canReplace(const Version& current,
                               versionCompatibilityOption_t option = VERSION_COMP_TYPE_VARIANT,
                               versionReplacePolicy_t policy = VERSION_REPLACE_NEWER) const;

        bool operator==(const Version& v) const { return compare(v) == 0; }
        bool operator!=(const Version& v) const { return compare(v) != 0; }
        bool operator< (const Version& v) const { return compare(v) <  0; }
        bool operator<=(const Version& v) const { return compare(v) <= 0; }
        bool operator> (const Version& v) const { return compare(v) >  0; }
        bool operator>=(const Version& v) const { return compare(v) >= 0; }

        inline uint8_t      major() const { return mMajor; };
        inline uint8_t      minor() const { return mMinor; };
        inline uint16_t     patch() const { return mPatch; };
        inline bool         isValid() const { return mValid; };
        inline const char*  tag() const { return mTag; };

        inline void         setPatch(uint16_t p) { mPatch = p; };

#if defined(VERSION_STRING_API)
        //  Arduino String API of version 1.x, kept for migration. Each call allocates.
        Version(const String& text, versionStringType_t format = VERSION_AUTO) :
            Version(text.c_str(), (size_t) text.length(), format) {}

        String toString(bool withTag = false) const {
            char buf[VERSION_STRING_SIZE];
            return String(toString(buf, sizeof(buf), withTag));
        }
        String toHexString() const {
            char buf[VERSION_HEX_SIZE];
            return String(toHexString(buf, sizeof(buf)));
        }
        String type() const { return String(mTag); }       // deprecated: use tag()

        //  String utilities. Not used for version parsing.
        static String left(const String& aS, uint16_t aN) {
            if ( aN >= aS.length() ) return aS;
            return aS.substring(0, aN);
        }
        static String right(const String& aS, uint16_t aN) {
            uint16_t l = aS.length();
            if ( aN >= l ) return aS;
            return aS.substring(l - aN, l);
        }
        static int32_t hex2dec(const String& hexVal) {      // skips non-hex characters
            uint32_t base = 1;
            uint32_t val = 0;
            for ( int i = (int) hexVal.length() - 1; i >= 0; i-- ) {
                char c = hexVal[i];
                int  d = ( c >= '0' && c <= '9' ) ? c - '0'
                       : ( c >= 'a' && c <= 'f' ) ? c - 'a' + 10
                       : ( c >= 'A' && c <= 'F' ) ? c - 'A' + 10 : -1;
                if ( d < 0 ) continue;
                val += (uint32_t) d * base;
                base = base * 16;
            }
            return (int32_t) val;
        }
#endif

    private:
        void parse(const char* s, size_t len, versionStringType_t format);
        bool fromHexString(const char* s, const char* e);
        bool fromString(const char* s, const char* e);
        void setTag(const char* tag, size_t len);

        uint8_t     mMajor;
        uint8_t     mMinor;
        uint16_t    mPatch;
        char        mTag[VERSION_TAG_LEN+1];
        bool        mValid;
};
