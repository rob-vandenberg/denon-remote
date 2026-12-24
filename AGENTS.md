# AGENTS.md: guide for AI agents and contributors

**`REQUIREMENTS.md` is the brief. Read it before anything else.**

## 1. Orientation

`ARCHITECTURE.md` says which file does what. The program is C++20 with Qt 6 Widgets.

## 2. Naming

| Context | Form |
|---|---|
| Project name, user-facing text | **Denon Remote** |
| Project identifier, repository name | `denon-remote` |
| Where a name must be one word | `denon_remote` |

## 3. Technology

Qt 6.8 or newer, CMake and Ninja. Nothing else is needed.

## 4. Golden rules

The tests never contact a real receiver, never use the real settings and never write in the real Downloads folder.

## 5. Code conventions

Every file shows its version and version history right after its includes. The project's version is in
`CMakeLists.txt`.
