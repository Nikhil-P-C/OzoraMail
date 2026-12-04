# fw - SDL3 application framework

Game-agnostic: window/renderer/audio bootstrap, main loop, state + overlay stacks, named input actions, asset cache,
sound/music, camera, collision maths, particles, post-processing, menu widget and on-screen touch controls.

* Full reference: [`docs/BLACK_BOOK.md`](../docs/BLACK_BOOK.md) (also `BLACK_BOOK.html`)
* Examples: [`examples/`](../examples) - four small apps, no assets required
* Tests: [`tests/fw_tests.cpp`](../tests/fw_tests.cpp) - `ctest --test-dir build`

```cpp
#include "fw/fw.h"
class MyApp : public fw::App { using fw::App::App; void onStart() override { pushState(std::make_unique<MyScreen>(*this)); } };
int main() { MyApp app({}); return app.init() ? app.run() : 1; }
```
Rule: nothing in this folder may include game code.
