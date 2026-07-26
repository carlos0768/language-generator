// swift-tools-version: 5.9
// Language Evolution Simulator — Swift Package
//
// Open this file directly in Xcode (File > Open...) and run the
// "LanguageEvolutionApp" scheme for the SwiftUI app, or use
// `swift run langevolve-spm demo` to validate the C++ engine under the
// Apple toolchain first. See docs/BUILD_MACOS.md.

import PackageDescription

let package = Package(
    name: "LanguageEvolutionSimulator",
    platforms: [
        .macOS(.v13)
    ],
    products: [
        .executable(name: "LanguageEvolutionApp",
                    targets: ["LanguageEvolutionApp"]),
        .executable(name: "langevolve-spm", targets: ["langevolve-spm"]),
    ],
    targets: [
        // C++20 simulation engine (also built by CMake on Linux; one source
        // of truth, two build fronts).
        .target(
            name: "LangEngine",
            path: "engine",
            exclude: ["CMakeLists.txt"],
            sources: ["src"],
            publicHeadersPath: "include",
            cxxSettings: [
                .headerSearchPath("third_party")
            ]
        ),

        // Objective-C++ bridge: pure-ObjC public header, C++ inside the .mm
        // only, so Swift imports it cleanly.
        .target(
            name: "LangBridge",
            dependencies: ["LangEngine"],
            path: "macos/LanguageEvolution/Bridge",
            sources: ["LESimulationBridge.mm"],
            publicHeadersPath: "include",
            cxxSettings: [
                .headerSearchPath("../../../engine/include"),
                .headerSearchPath("../../../engine/third_party")
            ]
        ),

        // SwiftUI macOS app.
        .executableTarget(
            name: "LanguageEvolutionApp",
            dependencies: ["LangBridge"],
            path: "macos/LanguageEvolution",
            exclude: ["Bridge"],
            sources: ["App", "Views", "ViewModels", "Services"]
        ),

        // The same CLI that CMake builds on Linux, for engine validation on
        // macOS without Xcode.
        .executableTarget(
            name: "langevolve-spm",
            dependencies: ["LangEngine"],
            path: "cli",
            exclude: ["CMakeLists.txt"],
            sources: ["main.cpp"]
        ),
    ],
    cxxLanguageStandard: .cxx20
)
