# Finans: notes for Claude

The docs are the reference; read the one that fits the task:

- [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md): building, tests, `--demo` and screenshots, translations, the game log, computer players and training, and the dialog style ("Dialogs").
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md): server, engine, clients and how they talk; the QML layout; how to extend the rules.
- [docs/PROTOCOL.md](docs/PROTOCOL.md): the network messages.
- [docs/RULES.md](docs/RULES.md): what is transcribed from the original game, and how unchecked data is marked.
- [docs/GLOSSARY.md](docs/GLOSSARY.md): Swedish game terms and their English names.

On this machine Qt is at `/opt/qt/6.12.1/gcc_64`: pass `-DCMAKE_PREFIX_PATH=/opt/qt/6.12.1/gcc_64` to CMake, and build with `-j16`.
