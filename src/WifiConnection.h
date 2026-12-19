#pragma once
#include <Arduino.h>
namespace WifiConnection {
extern char setupPassword[64];
void begin();
void tick();
bool connected();
bool setupMode();
const char* pin();
String address();
bool save(const String& network, const String& key);
}
