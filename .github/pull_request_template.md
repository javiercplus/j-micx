## Description

Briefly describe the purpose of this pull request, the changes introduced, and the motivation behind them.

Fixes #(issue) <!-- e.g. Fixes #123 -->

## Type of Change

- [ ] Bug fix (non-breaking change fixing an issue)
- [ ] New feature (non-breaking change adding functionality)
- [ ] Code refactoring / cleanup (no functional changes)
- [ ] Build system / CI / Documentation update
- [ ] Breaking change (fix or feature that would cause existing functionality to not work as expected)

## Component(s) Affected

- [ ] C++ GUI (ImGui / SDL2 / Tray)
- [ ] Java Server (HostServer / HttpsWsServer)
- [ ] USB ADB / Audiosacre (Zig)
- [ ] Build system / Makefile / Packaging
- [ ] Documentation

## How Has This Been Tested?

Please describe the tests you ran to verify your changes. Include details of your test environment (OS, desktop session, audio server).

- [ ] Builds successfully with `make clean && make`
- [ ] Tested on Linux (Distro: `...`, Session: `...`)
- [ ] Audio stream verified with PulseAudio/PipeWire
- [ ] No regression in single-instance or system tray behavior

## Code Quality Checklist

- [ ] My code adheres to the project's coding standards.
- [ ] C++ files are modularized and stay under the 800-line guideline where applicable.
- [ ] I have commented my code, particularly in hard-to-understand areas.
- [ ] I have updated the documentation / README if needed.
- [ ] My changes generate no new compiler or build warnings.
