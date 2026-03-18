# Chess

Small C chess engine with a terminal UI.

## Build

With `make`:

```sh
make
./build/chess
```

With CMake:

```sh
cmake -S . -B cmake-build
cmake --build cmake-build
./cmake-build/chess
```

## Run

The program accepts coordinate moves and common SAN-style input.

Examples:

```text
e2e4
e2 e4
Nf3
O-O
exd8=Q
```

Commands:

```text
undo
history
q
```

## ASCII Output

If you want plain ASCII pieces instead of Unicode:

```sh
CHESS_ASCII=1 ./build/chess
```

## Project Layout

```text
src/     engine + cli
include/ public headers
```
