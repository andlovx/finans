# Finans: notes for Claude

- Build: `cmake -S . -B build/debug -DCMAKE_PREFIX_PATH=/opt/qt/6.7.2/gcc_64 && cmake --build build/debug -j16`
- Tests: `ctest --test-dir build/debug --output-on-failure`
- Visual check without a display: `QT_QPA_PLATFORM=offscreen build/debug/src/app/finans --demo 4 --screenshot out.png --screenshot-delay 5000`
- Game logic belongs in `src/core/engine.cpp` only. Clients never change state; they send commands.
- Game data is JSON in `resources/data`. Mark anything not yet checked against the rule book with `"unverified": true` or `"placeholder": true`.
- UI strings use `qsTr`/`tr` with English source text. Swedish goes in `tools/fill_sv.py` (run `update_translations` first).
- Photos of the original game are in `images/`. Rules transcription status is in `docs/RULES.md`.
