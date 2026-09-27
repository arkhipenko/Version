#include "Version.h"
#include <string.h>

static bool isSpace(char c) {
    return ( c == ' ' || c == '\t' || c == '\r' || c == '\n' );
}

static int hexDigit(char c) {
    if ( c >= '0' && c <= '9' ) return c - '0';
    if ( c >= 'a' && c <= 'f' ) return c - 'a' + 10;
    if ( c >= 'A' && c <= 'F' ) return c - 'A' + 10;
    return -1;
}

//  Reads one or more decimal digits at p, up to max. Advances p past the digits.
static bool parseDecimal(const char*& p, const char* e, uint32_t max, uint32_t& out) {
    const char* start = p;
    uint32_t v = 0;
    while ( p < e && *p >= '0' && *p <= '9' ) {
        v = v * 10 + (uint32_t) (*p - '0');
        if ( v > max ) return false;
        p++;
    }
    if ( p == start ) return false;
    out = v;
    return true;
}

//  Appends the decimal digits of v at p. Returns false when they do not fit before e.
static bool putDecimal(char*& p, char* e, uint32_t v) {
    char digits[10];
    int n = 0;
    do {
        digits[n++] = (char) ('0' + v % 10);
        v /= 10;
    } while ( v );
    if ( e - p < n ) return false;
    while ( n ) *p++ = digits[--n];
    return true;
}

static bool putChar(char*& p, char* e, char c) {
    if ( p >= e ) return false;
    *p++ = c;
    return true;
}

Version::Version() :
    mMajor(0), mMinor(0), mPatch(0), mValid(false) {

    mTag[0] = '\0';
}

Version::Version(uint32_t number) :
    mMajor((uint8_t) (number >> 24)), mMinor((uint8_t) (number >> 16)), mPatch((uint16_t) number), mValid(true) {

    mTag[0] = '\0';
}

Version::Version(uint8_t major, uint8_t minor, uint16_t patch, const char* tag) :
    mMajor(major), mMinor(minor), mPatch(patch), mValid(true) {

    setTag(tag, tag ? strlen(tag) : 0);
}

Version::Version(const char* text, versionStringType_t format) :
    mMajor(0), mMinor(0), mPatch(0), mValid(false) {

    mTag[0] = '\0';
    if ( text ) parse(text, strlen(text), format);
}

Version::Version(const char* text, size_t len, versionStringType_t format) :
    mMajor(0), mMinor(0), mPatch(0), mValid(false) {

    mTag[0] = '\0';
    if ( text == NULL ) return;
    const char* nul = (const char*) memchr(text, '\0', len);
    if ( nul ) len = nul - text;
    parse(text, len, format);
}

void Version::parse(const char* s, size_t len, versionStringType_t format) {
    const char* e = s + len;
    while ( s < e && isSpace(*s) ) s++;
    while ( e > s && isSpace(e[-1]) ) e--;

    if ( format == VERSION_AUTO ) {
        format = ( memchr(s, '.', e - s) != NULL ) ? VERSION_STRING : VERSION_HEX;
    }

    switch ( format ) {
        case VERSION_HEX:
            mValid = fromHexString(s, e);
            break;

        case VERSION_STRING:
            mValid = fromString(s, e);
            break;

        default:
            break;
    }
}

//  Exactly 8 hex digits: TT VV PPPP.
bool Version::fromHexString(const char* s, const char* e) {
    if ( e - s != 8 ) return false;
    uint32_t n = 0;
    for ( ; s < e; s++ ) {
        int d = hexDigit(*s);
        if ( d < 0 ) return false;
        n = (n << 4) | (uint32_t) d;
    }
    mMajor = (uint8_t) (n >> 24);
    mMinor = (uint8_t) (n >> 16);
    mPatch = (uint16_t) n;
    return true;
}

//  [v]TYPE.VARIANT.PATCH[-TAG], decimal fields in range, nothing else after the patch.
bool Version::fromString(const char* s, const char* e) {
    uint32_t major, minor, patch;
    const char* p = s;

    if ( p < e && ( *p == 'v' || *p == 'V' ) ) p++;

    if ( !parseDecimal(p, e, 255, major) ) return false;
    if ( p >= e || *p != '.' ) return false;
    p++;
    if ( !parseDecimal(p, e, 255, minor) ) return false;
    if ( p >= e || *p != '.' ) return false;
    p++;
    if ( !parseDecimal(p, e, 65535, patch) ) return false;

    const char* tag = p;
    size_t tagLen = 0;
    if ( p < e ) {
        if ( *p != '-' || e - p < 2 ) return false;
        tag = p + 1;
        tagLen = e - tag;
    }

    mMajor = (uint8_t) major;
    mMinor = (uint8_t) minor;
    mPatch = (uint16_t) patch;
    setTag(tag, tagLen);
    return true;
}

//  Copies up to VERSION_TAG_LEN characters. Longer tags are truncated.
void Version::setTag(const char* tag, size_t len) {
    if ( tag == NULL ) len = 0;
    if ( len > VERSION_TAG_LEN ) len = VERSION_TAG_LEN;
    if ( len ) memcpy(mTag, tag, len);
    mTag[len] = '\0';
}

int Version::compare(const Version& v) const {
    uint32_t a = number();
    uint32_t b = v.number();
    return ( a > b ) - ( a < b );
}

int Version::comparePatch(const Version& v) const {
    return ( mPatch > v.mPatch ) - ( mPatch < v.mPatch );
}

bool Version::compatible(const Version& v, versionCompatibilityOption_t option) const {
    switch (option) {
        case VERSION_COMP_MAJOR_ONLY:
            return ( mMajor == v.mMajor );

        case VERSION_COMP_MINOR_ONLY:
            return ( mMinor == v.mMinor );

        case VERSION_COMP_MAJOR_MINOR:
            return ( mMajor == v.mMajor && mMinor == v.mMinor );

        case VERSION_COMP_NONE:
        default:
            return true;
    }
}

//  True when this (offered) version may replace current: both valid, compatible under
//  option, and ordered by compare() as the policy requires.
bool Version::canReplace(const Version& current, versionCompatibilityOption_t option, versionReplacePolicy_t policy) const {
    if ( !mValid || !current.mValid ) return false;
    if ( !compatible(current, option) ) return false;

    switch ( policy ) {
        case VERSION_REPLACE_ANY:
            return true;

        case VERSION_REPLACE_NOT_OLDER:
            return compare(current) >= 0;

        case VERSION_REPLACE_NEWER:
        default:
            return compare(current) > 0;
    }
}

//  "T.V.P" or "T.V.P-TAG". A buffer that is too small receives an empty string.
const char* Version::toString(char* buf, size_t size, bool withTag) const {
    if ( buf == NULL || size == 0 ) return "";

    char* p = buf;
    char* e = buf + size - 1;       // room for the NUL
    bool ok = putDecimal(p, e, mMajor) && putChar(p, e, '.') &&
              putDecimal(p, e, mMinor) && putChar(p, e, '.') &&
              putDecimal(p, e, mPatch);

    if ( ok && withTag && mTag[0] ) {
        size_t n = strlen(mTag);
        ok = putChar(p, e, '-') && (size_t) (e - p) >= n;
        if ( ok ) {
            memcpy(p, mTag, n);
            p += n;
        }
    }

    *( ok ? p : buf ) = '\0';
    return buf;
}

//  8 lower-case hex digits. A buffer smaller than VERSION_HEX_SIZE receives an empty string.
const char* Version::toHexString(char* buf, size_t size) const {
    static const char digits[] = "0123456789abcdef";

    if ( buf == NULL || size == 0 ) return "";
    if ( size < VERSION_HEX_SIZE ) {
        buf[0] = '\0';
        return buf;
    }

    uint32_t n = number();
    for ( int i = 7; i >= 0; i-- ) {
        buf[i] = digits[n & 0xF];
        n >>= 4;
    }
    buf[8] = '\0';
    return buf;
}

uint32_t Version::number() const {
    return VERSION_NUMBER(mMajor, mMinor, mPatch);
}
