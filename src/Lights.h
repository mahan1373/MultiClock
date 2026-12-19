#pragma once
#include <stdint.h>
namespace Lights {
void begin();
void tick(uint32_t now,bool dim,int percent);
}
