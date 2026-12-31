#pragma once
#include <string>
#include <vector>
#include <stdint.h>
class IInput;
namespace BleOutput {
void poll();
uint32_t epoch();
bool devices(std::vector<std::string>& names);
bool forget(const std::string& address);
bool selected();
bool online();
bool pair(IInput& input);
void useUsb();
std::string host();
bool send(const std::string& text, const uint8_t* layout, bool appendEnter, uint32_t generation);
}
