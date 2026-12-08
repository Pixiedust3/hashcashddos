# HashCash DDoS prevention

A Qt 6 desktop demo of hashcash proof-of-work as DDoS protection. Instead of letting
clients send requests for free, each request must carry a minted token that cost real
CPU time to compute.

## Demo

![livehash demo](livehash.gif)

## How it works

1. Client builds a challenge string `resource:timestamp` and searches for a nonce such
   that `SHA-256(challenge:nonce)` has N leading zero bits (N = difficulty).
2. The token `challenge:nonce` is sent over TCP to the server as `token|bits`.
3. The server re-hashes the token once, counts the leading zero bits, and replies
   `ACCEPT` or `REJECT`. Minting is expensive, verification is cheap.

## Implementation

- `hashcash.cpp/h` - `HashcashMinter`: chunked nonce search (5000 hashes per timer tick
  so the UI stays responsive), plus static `hashHex()` / `verify()` helpers.
- `Tcpserver.cpp/h` - `HashcashServer`: listens on port 9999, verifies incoming tokens,
  replies `ACCEPT`/`REJECT`.
- `mainwindow.cpp/h` - GUI wiring only; all Status/Result/progress widgets are created
  at runtime, `mainwindow.ui` is not modified by the code.
  - Start Server toggles to Stop Server (stopping also cancels any in-flight request)
  - Single Request: mint one token, send it, show the verdict
  - Multiple Requests: 5 sequential mint+verify runs with a summary

## Build and run

Requires Qt 6 (Widgets + Network) and CMake.

```bash
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/path/to/Qt/6.x/gcc_64
cmake --build build
./build/NTC_ddos
```

Or open `CMakeLists.txt` in Qt Creator and run.

## Usage

1. Press **Start Server** (listens on 127.0.0.1:9999).
2. Optionally edit the request name and difficulty bits (defaults: `example.com/register`, 16).
3. Press **Single Request** or **Multiple Requests**. The Result pane shows the token,
   its hash, and the server verdict.
