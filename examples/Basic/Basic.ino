//  Version library: create, parse, print and compare versions.

#include <Arduino.h>
#include <Version.h>

//  Firmware version of this build: type 4, variant 1, patch 70, tag "rc9".
const Version appVersion(4, 1, 70, "rc9");

//  Packed form as a compile-time constant, for tables and binary records.
const uint32_t kAppVersionNumber = VERSION_NUMBER(4, 1, 70);

void printVersion(const char* label, const Version& v) {
    char text[VERSION_STRING_SIZE];
    char hex[VERSION_HEX_SIZE];

    Serial.print(label);
    if ( !v.isValid() ) {
        Serial.println("invalid");
        return;
    }
    Serial.print(v.toString(text, sizeof(text), true));
    Serial.print("  hex=");
    Serial.print(v.toHexString(hex, sizeof(hex)));
    Serial.print("  number=0x");
    Serial.println(v.number(), HEX);
}

void setup() {
    Serial.begin(115200);
    delay(1000);

    printVersion("this build:   ", appVersion);

    //  The format is detected automatically: dotted text or 8 hex digits.
    printVersion("from string:  ", Version("v4.1.72"));
    printVersion("from hex:     ", Version("04010048"));
    printVersion("from number:  ", Version(kAppVersionNumber));

    //  A buffer that is not NUL-terminated, such as a BLE characteristic value.
    const char payload[] = { '4', '.', '1', '.', '7', '3' };
    printVersion("from payload: ", Version(payload, sizeof(payload)));

    //  Malformed or out-of-range text gives an invalid version.
    printVersion("\"300.1.1\":    ", Version("300.1.1"));
    printVersion("\"4.1\":        ", Version("4.1"));

    //  Comparisons use the numbers only. The tag is ignored.
    Serial.print("4.1.72 > this build: ");
    Serial.println(Version("4.1.72") > appVersion ? "yes" : "no");
    Serial.print("4.1.70 == 4.1.70-rc9: ");
    Serial.println(appVersion == "4.1.70" ? "yes" : "no");
}

void loop() {
}
