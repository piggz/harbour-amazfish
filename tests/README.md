# Tests

Built with every flavor (Qt 5.6 to Qt 6) when `BUILD_TESTING` is on. Replace `kirigami` with `silica` or `uuitk`.

```bash
cmake -B build -G Ninja -DFLAVOR=kirigami -DBUILD_TESTING=ON
cmake --build build
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

- `ui_screenshots` - the app opens every page from `screenshots.steps` and saves it to `screenshots/`. Without
  `dbus-run-session` this test is not added. The kirigami flavor also makes `ui_screenshots_dark`.
  The steps are described in `../screenshotsteps/screenshotsteps.h`.
- `tst_steps-*` - the steps on a small QML window, `steps/steps.qml`: every step works, and a failed step gives
  exit code 1.

- `cpp/` - Qt Test unit tests of C++ code without Bluetooth, for example `TypeConversion`.
- `qml/` - Qt Quick Test. `tst_ComponentsLoad.qml` compiles every component from the app resources;
  the other files test single components.

Coverage of the C++ code (gcov):

```bash
cmake -B build-cov -G Ninja -DFLAVOR=kirigami -DBUILD_TESTING=ON -DENABLE_COVERAGE=ON
cmake --build build-cov && ctest --test-dir build-cov
gcovr -r . build-cov --html-details coverage.html
```

QML code has no line coverage in open-source Qt.
