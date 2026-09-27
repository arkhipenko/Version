//  Host unit tests for the Version library. Run with tests/host/run.sh.
//  Built twice: char API only (no Arduino headers on the include path), and with
//  VERSION_STRING_API against the String stand-in in fake_arduino.

#include "Version.h"
#include <stdio.h>
#include <string.h>

static int gFail = 0;
static int gPass = 0;

#define CHECK(cond) do { \
    if ( cond ) gPass++; \
    else { gFail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

static bool streq(const char* a, const char* b) { return strcmp(a, b) == 0; }

static const char* str(const Version& v, bool withTag = true) {
    static char buf[VERSION_STRING_SIZE];
    return v.toString(buf, sizeof(buf), withTag);
}

static const char* hex(const Version& v) {
    static char buf[VERSION_HEX_SIZE];
    return v.toHexString(buf, sizeof(buf));
}

//  Expects a valid version with the given fields and tag.
static void expectVersion(const Version& v, unsigned t, unsigned var, unsigned p, const char* tag, const char* input) {
    bool ok = v.isValid() && v.major() == t && v.minor() == var && v.patch() == p && streq(v.tag(), tag);
    if ( ok ) { gPass++; return; }
    gFail++;
    printf("FAIL \"%s\": got valid=%d %s, expected %u.%u.%u tag='%s'\n", input, v.isValid(), str(v), t, var, p, tag);
}

//  Expects an invalid 0.0.0 with an empty tag.
static void expectInvalid(const Version& v, const char* input) {
    bool ok = !v.isValid() && v.number() == 0 && v.tag()[0] == '\0';
    if ( ok ) { gPass++; return; }
    gFail++;
    printf("FAIL \"%s\": expected invalid 0.0.0, got valid=%d %s\n", input, v.isValid(), str(v));
}

static void testConstruction() {
    Version d;
    CHECK( !d.isValid() );
    CHECK( d.number() == 0 );

    expectVersion(Version((uint32_t) 0x04010046), 4, 1, 70, "", "number 0x04010046");
    expectVersion(Version((uint32_t) 0), 0, 0, 0, "", "number 0");
    CHECK( streq(str(Version((uint32_t) 0xFFFFFFFF)), "255.255.65535") );

    expectVersion(Version(4, 1, 70), 4, 1, 70, "", "4,1,70");
    expectVersion(Version(4, 1, 70, "rc9"), 4, 1, 70, "rc9", "4,1,70,rc9");
    expectVersion(Version(4, 1, 70, NULL), 4, 1, 70, "", "4,1,70,NULL");

    Version lt(1, 2, 3, "0123456789abcdef0123456789ABCDEF-truncated");
    CHECK( strlen(lt.tag()) == VERSION_TAG_LEN );
    CHECK( streq(lt.tag(), "0123456789abcdef0123456789ABCDEF") );

    expectInvalid(Version((const char*) NULL), "NULL text");
    expectInvalid(Version((const char*) NULL, (size_t) 5), "NULL text with length");
}

static void testParseHex() {
    expectVersion(Version("04010046", VERSION_HEX), 4, 1, 70, "", "04010046");
    expectVersion(Version("0401004F", VERSION_HEX), 4, 1, 79, "", "0401004F");
    expectVersion(Version("ffffffff", VERSION_HEX), 255, 255, 65535, "", "ffffffff");
    expectVersion(Version(" 04010046\r\n", VERSION_HEX), 4, 1, 70, "", "04010046 with whitespace");

    const char* bad[] = { "zz010046", "0401004", "040100466", "", "0x010046", "4.1.1234", "0401 046", "-4010046" };
    for ( const char* s : bad ) expectInvalid(Version(s, VERSION_HEX), s);
}

static void testParseString() {
    expectVersion(Version("4.1.70", VERSION_STRING), 4, 1, 70, "", "4.1.70");
    expectVersion(Version("v4.1.70", VERSION_STRING), 4, 1, 70, "", "v4.1.70");
    expectVersion(Version("V4.1.70", VERSION_STRING), 4, 1, 70, "", "V4.1.70");
    expectVersion(Version(" 4.1.70\r\n", VERSION_STRING), 4, 1, 70, "", "4.1.70 with whitespace");
    expectVersion(Version("4.1.67-rc9", VERSION_STRING), 4, 1, 67, "rc9", "4.1.67-rc9");
    expectVersion(Version("4.1.67-rc.9-dirty", VERSION_STRING), 4, 1, 67, "rc.9-dirty", "4.1.67-rc.9-dirty");
    expectVersion(Version("255.255.65535", VERSION_STRING), 255, 255, 65535, "", "255.255.65535");
    expectVersion(Version("0.0.0", VERSION_STRING), 0, 0, 0, "", "0.0.0");
    expectVersion(Version("04.01.0070", VERSION_STRING), 4, 1, 70, "", "04.01.0070");

    const char* bad[] = {
        "300.1.1", "1.256.1", "1.2.65536", "1.2.70000", "99999999999.1.1",
        "1.x.3", "1.2", "1..3", ".1.2", "1.2.", "-1.2.3", "a.b.c", "", "   ",
        "1.2.3-", "1.2.3+build", "1.2.3 x", "1.2.3.4", "vv1.2.3", "v", "1.2.3rc9"
    };
    for ( const char* s : bad ) expectInvalid(Version(s, VERSION_STRING), s);
}

static void testParseAuto() {
    expectVersion(Version("4.1.1234"), 4, 1, 1234, "", "auto 4.1.1234");
    expectVersion(Version("10.2.345"), 10, 2, 345, "", "auto 10.2.345");
    expectVersion(Version("04010046"), 4, 1, 70, "", "auto 04010046");
    expectVersion(Version("v4.1.67-rc9"), 4, 1, 67, "rc9", "auto v4.1.67-rc9");
    expectInvalid(Version("4.1"), "auto 4.1");
    expectInvalid(Version("hello"), "auto hello");
    expectInvalid(Version(""), "auto empty");

    //  Stored enum values must not move.
    CHECK( VERSION_HEX == 0 );
    CHECK( VERSION_STRING == 1 );
    CHECK( VERSION_AUTO == 2 );
}

static void testParseLength() {
    //  A buffer that is not NUL-terminated, as in a BLE characteristic value.
    const char payload[] = { '4', '.', '1', '.', '7', '0', 'X', 'Y' };
    expectVersion(Version(payload, (size_t) 6), 4, 1, 70, "", "payload length 6");
    expectInvalid(Version(payload, sizeof(payload)), "payload length 8");

    //  A NUL inside len ends the text.
    const char padded[] = "4.1.70\0\0\0";
    expectVersion(Version(padded, sizeof(padded)), 4, 1, 70, "", "NUL-padded");
    expectVersion(Version("04010046zz", (size_t) 8, VERSION_HEX), 4, 1, 70, "", "hex length 8");
    expectInvalid(Version("4.1.70", (size_t) 0), "length 0");
}

static void testOutput() {
    Version v(4, 1, 70, "rc9");
    char buf[VERSION_STRING_SIZE];
    CHECK( streq(v.toString(buf, sizeof(buf)), "4.1.70") );
    CHECK( streq(v.toString(buf, sizeof(buf), true), "4.1.70-rc9") );
    CHECK( v.toString(buf, sizeof(buf)) == buf );
    CHECK( streq(str(Version(4, 1, 70)), "4.1.70") );
    CHECK( streq(hex(v), "04010046") );
    CHECK( streq(hex(Version(255, 255, 65535)), "ffffffff") );
    CHECK( streq(hex(Version(0, 0, 0)), "00000000") );
    CHECK( v.number() == 0x04010046UL );

    //  Largest value fits VERSION_STRING_SIZE exactly.
    Version big(255, 255, 65535, "0123456789abcdef0123456789abcdef");
    CHECK( streq(big.toString(buf, sizeof(buf), true), "255.255.65535-0123456789abcdef0123456789abcdef") );
    CHECK( strlen(buf) == VERSION_STRING_SIZE - 1 );

    //  Too small: empty string, never a truncated version.
    char small[7];
    CHECK( streq(v.toString(small, sizeof(small)), "4.1.70") );
    CHECK( streq(v.toString(small, 6), "") );
    CHECK( streq(v.toString(small, sizeof(small), true), "") );
    char h[8];
    CHECK( streq(v.toHexString(h, sizeof(h)), "") );
    CHECK( streq(v.toString(NULL, 10), "") );
    CHECK( streq(v.toString(buf, 0), "") );
    CHECK( streq(v.toHexString(NULL, 9), "") );

    //  Round trips.
    CHECK( streq(str(Version(str(v))), "4.1.70-rc9") );
    CHECK( Version(hex(v)) == v );
    CHECK( Version(v.number()) == v );
}

static void testCompare() {
    Version hi(200, 0, 0), lo(1, 0, 0);
    CHECK( hi.compare(lo) == 1 );
    CHECK( lo.compare(hi) == -1 );
    CHECK( hi.compare(hi) == 0 );
    CHECK( Version(255, 255, 65535).compare(Version(0, 0, 0)) == 1 );
    CHECK( Version(4, 1, 70).compare(Version(4, 2, 1)) == -1 );
    CHECK( Version(4, 2, 1).compare(Version(4, 1, 70)) == 1 );

    //  The tag is ignored.
    CHECK( Version(4, 1, 67, "rc9") == Version(4, 1, 67) );
    CHECK( Version(4, 1, 67, "rc9").compare(Version(4, 1, 67, "rc1")) == 0 );

    Version a(4, 1, 70), b(4, 1, 71);
    CHECK( a <  b );
    CHECK( a <= b );
    CHECK( b >  a );
    CHECK( b >= a );
    CHECK( a != b );
    CHECK( a == "4.1.70" );                 //  implicit parse of the right-hand side
    CHECK( !(a < a) && a <= a && a >= a );

    CHECK( b.comparePatch(a) == 1 );
    CHECK( a.comparePatch(b) == -1 );
    CHECK( a.comparePatch(a) == 0 );
    CHECK( Version(4, 1, 65535).comparePatch(Version(4, 1, 0)) == 1 );
    CHECK( Version(4, 1, 0).comparePatch(Version(4, 1, 65535)) == -1 );
    CHECK( Version(5, 9, 3).comparePatch(Version(4, 1, 2)) == 1 );    //  patch only
}

static void testCompatible() {
    Version dev(4, 1, 70);
    Version sameVariant(4, 1, 72), otherVariant(4, 2, 72), otherType(5, 1, 72);

    CHECK( dev.compatible(sameVariant) );                 //  default: type and variant
    CHECK( !dev.compatible(otherVariant) );
    CHECK( !dev.compatible(otherType) );

    CHECK( dev.compatible(sameVariant, VERSION_COMP_TYPE_VARIANT) );
    CHECK( !dev.compatible(otherVariant, VERSION_COMP_TYPE_VARIANT) );

    CHECK( dev.compatible(sameVariant, VERSION_COMP_TYPE) );
    CHECK( dev.compatible(otherVariant, VERSION_COMP_TYPE) );
    CHECK( !dev.compatible(otherType, VERSION_COMP_TYPE) );

    CHECK( dev.compatible(otherType, VERSION_COMP_ANY) );
    CHECK( dev.compatible(otherType, VERSION_COMP_MINOR_ONLY) );
    CHECK( !dev.compatible(otherVariant, VERSION_COMP_MINOR_ONLY) );

    CHECK( VERSION_COMP_ANY == VERSION_COMP_NONE );
    CHECK( VERSION_COMP_TYPE == VERSION_COMP_MAJOR_ONLY );
    CHECK( VERSION_COMP_TYPE_VARIANT == VERSION_COMP_MAJOR_MINOR );
}

static void testCanReplace() {
    Version cur(4, 1, 70);

    //  Default: same type and variant, newer (the vo2 dfu_core rule).
    CHECK( Version(4, 1, 71).canReplace(cur) );
    CHECK( Version(4, 1, 71, "rc1").canReplace(cur) );
    CHECK( !Version(4, 1, 70).canReplace(cur) );
    CHECK( !Version(4, 1, 70, "final").canReplace(Version(4, 1, 70, "rc9")) );
    CHECK( !Version(4, 1, 69).canReplace(cur) );
    CHECK( !Version(4, 2, 90).canReplace(cur) );
    CHECK( !Version(5, 1, 90).canReplace(cur) );

    //  Same or newer (the dti rule).
    CHECK( Version(4, 1, 70).canReplace(cur, VERSION_COMP_TYPE_VARIANT, VERSION_REPLACE_NOT_OLDER) );
    CHECK( !Version(4, 1, 69).canReplace(cur, VERSION_COMP_TYPE_VARIANT, VERSION_REPLACE_NOT_OLDER) );

    //  Downgrade allowed, compatibility still enforced.
    CHECK( Version(4, 1, 1).canReplace(cur, VERSION_COMP_TYPE_VARIANT, VERSION_REPLACE_ANY) );
    CHECK( !Version(4, 2, 1).canReplace(cur, VERSION_COMP_TYPE_VARIANT, VERSION_REPLACE_ANY) );

    //  Type only: ordered by compare(), so another variant with a higher VARIANT is newer.
    CHECK( Version(4, 2, 1).canReplace(cur, VERSION_COMP_TYPE) );
    CHECK( !Version(4, 0, 99).canReplace(cur, VERSION_COMP_TYPE) );
    CHECK( !Version(5, 0, 0).canReplace(cur, VERSION_COMP_TYPE) );
    CHECK( Version(5, 0, 0).canReplace(cur, VERSION_COMP_ANY) );

    //  Invalid on either side is never admissible.
    CHECK( !Version("4.1").canReplace(cur, VERSION_COMP_ANY, VERSION_REPLACE_ANY) );
    CHECK( !Version(4, 1, 71).canReplace(Version(), VERSION_COMP_ANY, VERSION_REPLACE_ANY) );
}

//  Compile-time packing.
static_assert( VERSION_NUMBER(4, 1, 70) == 0x04010046UL, "VERSION_NUMBER layout" );
static_assert( VERSION_NUMBER(255, 255, 65535) == 0xFFFFFFFFUL, "VERSION_NUMBER max" );
static_assert( VERSION_NUMBER(0x104, 0x201, 0x10046) == 0x04010046UL, "VERSION_NUMBER masks fields" );

static const uint32_t kBuildVersion = VERSION_NUMBER(4, 1, 70);     //  static initializer

static int classify(uint32_t n) {
    switch ( n ) {                                                  //  case labels
        case VERSION_NUMBER(4, 1, 70): return 1;
        case VERSION_NUMBER(4, 1, 71): return 2;
        default: return 0;
    }
}

static void testVersionNumber() {
    CHECK( kBuildVersion == Version(4, 1, 70).number() );
    CHECK( classify(Version("4.1.71").number()) == 2 );
    CHECK( Version(VERSION_NUMBER(4, 1, 70)) == Version(4, 1, 70) );
}

static void testMutationAndAliases() {
    Version v(4, 1, 70, "rc9");
    v.setPatch(0);
    CHECK( streq(str(v), "4.1.0-rc9") );
    CHECK( VERSION_TYPE_LEN == VERSION_TAG_LEN );
    CHECK( VERSION_LIBRARY_VERSION == 20000 );
    CHECK( streq(VERSION_LIBRARY_VERSION_STRING, "2.0.0") );
    CHECK( sizeof(Version) == 38 );
}

static int constUse(const Version& a, const Version& b) {
    char buf[VERSION_STRING_SIZE];
    return a.compare(b) + a.major() + (a.isValid() ? 1 : 0) + (int) strlen(a.toString(buf, sizeof(buf)));
}

#if defined(VERSION_STRING_API)

static void testStringApi() {
    Version s(String("4.1.70-rc9"));
    expectVersion(s, 4, 1, 70, "rc9", "String 4.1.70-rc9");
    expectVersion(Version(String("04010046"), VERSION_HEX), 4, 1, 70, "", "String hex");
    expectInvalid(Version(String("4.1")), "String 4.1");
    CHECK( s.toString() == "4.1.70" );
    CHECK( s.toString(true) == "4.1.70-rc9" );
    CHECK( s.toHexString() == "04010046" );
    CHECK( s.type() == "rc9" );

    CHECK( Version::left("abcdef", 2) == "ab" );
    CHECK( Version::right("abcdef", 2) == "ef" );
    CHECK( Version::left("abc", 5) == "abc" );
    CHECK( Version::right("abc", 3) == "abc" );
    CHECK( Version::hex2dec("ff") == 255 );
    CHECK( Version::hex2dec(String('a')) == 10 );
    CHECK( Version::hex2dec("z") == 0 );
    CHECK( Version::hex2dec("0401") == 1025 );
    CHECK( Version::hex2dec("0x1F") == 31 );          //  non-hex characters are skipped
    CHECK( Version::hex2dec("ffffffff") == -1 );
}

//  Call patterns copied from existing 1.x consumers. With VERSION_STRING_API they must compile.
static uint32_t consumerPatterns() {
    Version appVersion(4, 1, 67, "rc9");                              //  gen4 Configuration
    appVersion.setPatch(0);                                           //  gen4 main.cpp
    Version pkg((uint8_t) 4, (uint8_t) 1, (uint16_t) 3);              //  vo2 dfu_core
    bool ok = pkg.compatible(appVersion, VERSION_COMP_MAJOR_MINOR) && pkg.comparePatch(appVersion) > 0;
    Version s(String("4.1.70"), VERSION_STRING);                      //  gen4 flasher, dti
    Version h(String("04010046"), VERSION_HEX);
    String chipId = Version::right(String("a1b2c3d4e5f6"), 6);        //  bplx main.cpp
    int32_t c = Version::hex2dec(String(chipId[chipId.length() - 1]));//  gen4 Ble.cpp
    const char* logText = pkg.toString().c_str();                     //  vo2 dfu_core logging
    (void) logText;
    if ( s.compare(h) == 0 && ok && c >= 0 && h.isValid() ) return appVersion.number();
    return s.type().length();
}

#endif

int main() {
    testConstruction();
    testParseHex();
    testParseString();
    testParseAuto();
    testParseLength();
    testOutput();
    testCompare();
    testCompatible();
    testCanReplace();
    testVersionNumber();
    testMutationAndAliases();
    CHECK( constUse(Version(1, 2, 3), Version(1, 2, 3)) > 0 );
#if defined(VERSION_STRING_API)
    testStringApi();
    CHECK( consumerPatterns() == 0x04010000UL );
    printf("[String API] ");
#else
    printf("[char API] ");
#endif

    printf("%s: %d passed, %d failed\n", gFail ? "FAILED" : "OK", gPass, gFail);
    return gFail ? 1 : 0;
}
