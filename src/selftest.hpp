// Headless self-test: the engine checks the browser version had, run against
// the real C++ code, so the app can be verified in CI without a mouse.
//
// A report file is written instead of printing, because the app is a GUI
// subsystem binary and has no console of its own.
#pragma once
#include <string>

int runSelfTest(const std::wstring& reportPath);
