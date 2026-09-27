//  ESP-IDF smoke test: the char API with no Arduino framework.

#include <stdio.h>
#include "Version.h"

static const Version kFirmware(VERSION_NUMBER(4, 1, 70));

extern "C" void app_main(void) {
    char offeredText[VERSION_STRING_SIZE];
    char currentText[VERSION_STRING_SIZE];
    char hex[VERSION_HEX_SIZE];

    Version offered("v4.1.72-rc1");
    printf("offered %s (%s), current %s, install: %s\n",
           offered.toString(offeredText, sizeof(offeredText), true),
           offered.toHexString(hex, sizeof(hex)),
           kFirmware.toString(currentText, sizeof(currentText)),
           offered.canReplace(kFirmware) ? "yes" : "no");
}
