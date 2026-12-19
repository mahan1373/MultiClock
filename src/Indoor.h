#pragma once
namespace Indoor {
struct Reading {
  float celsius=0,humidity=0;
  bool valid=false,failed=false;
};
bool begin();
bool poll(Reading& reading);
}
