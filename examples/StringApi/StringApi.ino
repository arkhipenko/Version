//  Version library: the Arduino String API of version 1.x, for code not yet migrated.
//
//  Prefer defining VERSION_STRING_API as a build flag for the whole project, for example
//  build_flags = -D VERSION_STRING_API in platformio.ini. The Arduino IDE has no per-sketch
//  build flags, so this sketch defines it before the include. That works because every String
//  method is inline in Version.h and the class layout does not change.

#define VERSION_STRING_API
#include <Arduino.h>
#include <Version.h>

void setup() {
    Serial.begin(115200);
    delay(1000);

    String text = "4.1.67-rc9";
    Version v(text, VERSION_STRING);        //  String constructor

    Serial.println(v.toString(true));       //  String toString()
    Serial.println(v.toHexString());        //  String toHexString()
    Serial.println(v.type());               //  deprecated: use tag()

    String serial = Version::right("a1b2c3d4e5f6", 6);
    Serial.println(serial);
    Serial.println(Version::hex2dec("ff"));
}

void loop() {
}
