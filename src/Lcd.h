#pragma once
#include <stdint.h>
namespace Lcd {
constexpr int Width=128, Height=160;
bool begin();
void present(uint16_t* pixels);
}
