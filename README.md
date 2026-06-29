# edi

A small terminal text editor in C with basic editing, multicursor selection, and undo support.

## Features

- Raw terminal input with arrow keys, page navigation, and basic editing
- File open/save support
- Multicursor "accept next occurrence" with `Ctrl-D`
- Skip occurrence chord with `Ctrl-K` then `Ctrl-D`
- Undo with `Ctrl-Z`
- Simple match highlighting for pending multicursor additions

## Build

```sh
mkdir -p build
cmake -S . -B build
cmake --build build -j
```

## Run

```sh
./build/edi [filename]
```

## Keybindings

- `Ctrl-S` — save
- `Ctrl-Q` — quit
- `Ctrl-F` — find
- `Ctrl-D` — add next occurrence of the word under the cursor
- `Ctrl-K`, `Ctrl-D` — skip the next occurrence and add the following one
- `Ctrl-Z` — undo

## Notes

This editor is intentionally simple and designed for experimentation with terminal rendering and editor features in C.
