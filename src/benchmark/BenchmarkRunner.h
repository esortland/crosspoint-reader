#pragma once

class GfxRenderer;
class MappedInputManager;
class HalGPIO;

namespace BenchmarkRunner {

void begin(GfxRenderer& renderer, MappedInputManager& mappedInput, HalGPIO& gpio);
void loop();
bool isActive();

}  // namespace BenchmarkRunner
