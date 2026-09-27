//  Version library: decide whether an offered firmware image or settings file may be used.
//
//  Firmware must match both the device type and the hardware variant, and must be newer.
//  A settings file shared by every variant of the type only has to match the type.

#include <Arduino.h>
#include <Version.h>

const Version device(4, 1, 70);     //  type 4, hardware variant 1, patch 70

void check(const char* text) {
    Version offered(text);

    //  Firmware image: same type and variant, newer. These are the canReplace() defaults.
    bool firmware = offered.canReplace(device);

    //  Settings file: same type, any variant, any release.
    bool settings = offered.canReplace(device, VERSION_COMP_TYPE, VERSION_REPLACE_ANY);

    Serial.print(text);
    Serial.print("  firmware: ");
    Serial.print(firmware ? "install" : "reject ");
    Serial.print("  settings: ");
    Serial.println(settings ? "accept" : "reject");
}

void setup() {
    Serial.begin(115200);
    delay(1000);

    char buf[VERSION_STRING_SIZE];
    Serial.print("device ");
    Serial.println(device.toString(buf, sizeof(buf)));

    check("4.1.72");    //  firmware: install  settings: accept
    check("4.1.70");    //  firmware: reject   settings: accept  (same release)
    check("4.1.69");    //  firmware: reject   settings: accept  (older)
    check("4.2.90");    //  firmware: reject   settings: accept  (other variant)
    check("5.1.90");    //  firmware: reject   settings: reject  (other type)
    check("4.1");       //  firmware: reject   settings: reject  (invalid)

    //  Reinstalling the same release, for example after a failed update:
    Serial.print("4.1.70 reinstall: ");
    Serial.println(Version("4.1.70").canReplace(device, VERSION_COMP_TYPE_VARIANT, VERSION_REPLACE_NOT_OLDER) ? "yes" : "no");
}

void loop() {
}
