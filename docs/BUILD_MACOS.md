# Building on macOS

Requirements: macOS 13+, Xcode 15+ (Swift 5.9).

The repository is a Swift Package (`Package.swift` at the root) with four
targets:

| Target | What it is |
|---|---|
| `LangEngine` | the C++20 engine (same sources CMake builds on Linux) |
| `LangBridge` | Objective-C++ bridge exposing an ObjC API to Swift |
| `LanguageEvolutionApp` | the SwiftUI app |
| `langevolve-spm` | the C++ CLI, for engine validation without the app |

## Step 1 — validate the engine under the Apple toolchain

Before touching the GUI, confirm the C++ engine builds and behaves
identically under Apple clang/libc++:

```sh
swift build
swift run langevolve-spm demo
```

You should see the Proto-X demo output (family tree, vocabulary evolution,
derivation chains, grammar timeline). Determinism check:

```sh
swift run langevolve-spm simulate --out /tmp/proj.json --generations 300
swift run langevolve-spm verify /tmp/proj.json --determinism
```

The engine's RNG and distributions are hand-rolled to be bit-portable, so a
project simulated on Linux re-verifies on macOS and vice versa.

## Step 2 — run the app

**Recommended: build a real .app bundle** (macOS only shows windows of
processes it considers regular apps; a bare SwiftPM executable has no
Info.plist, which can leave the app running with no visible window):

```sh
./scripts/make_app.sh     # builds build-app/LanguageEvolution.app and opens it
```

Development loop via Xcode also works:

```sh
open Package.swift        # opens the package in Xcode
```

In Xcode: select the **LanguageEvolutionApp** scheme → Run (⌘R). The app
promotes itself to a regular foreground application at launch
(`AppActivator`), so the window should appear even unbundled; if it ever
does not, use `./scripts/make_app.sh`.

Or from the terminal:

```sh
swift run LanguageEvolutionApp
```

In the app: **⌘R / the Run button** opens the simulation sheet (seed,
generations, intensities, branching) and runs the bundled Proto-X demo
language. The sidebar switches between Vocabulary / Grammar / Phonology /
Rules / Family Tree / Comparison / Event Timeline; the slider at the bottom
scrubs through time and updates every view simultaneously. ⌘S / ⌘O save and
reopen project JSON files (interchangeable with the CLI's `--out` /
`inspect` files).

## CMake on macOS (optional)

The engine, CLI, tests and benchmarks also build with CMake on macOS:

```sh
cmake -B build -G Ninja
ninja -C build
ctest --test-dir build
```

## Troubleshooting

- **The app target fails to build but `langevolve-spm` runs** — the engine
  is fine; the issue is in the Swift/ObjC++ layer, which was authored in a
  Linux environment without a Swift toolchain. Please open an issue with the
  Xcode error output.
- **Xcode indexes but doesn't offer the app scheme** — Product > Scheme >
  Manage Schemes, and enable `LanguageEvolutionApp`.
- **`swift build` errors about C++ interoperability** — not needed; the app
  imports only the pure-ObjC `LangBridge` header. Make sure you are on
  Swift 5.9+ (`swift --version`).
