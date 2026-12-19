// swift-tools-version: 5.10
//
// Aviary Swift Package
//
// A standalone Swift package wrapping Aviary's C ABI with a Swift API and
// an off-main-thread preload (Aviary.preload()).
//
//   - `AviaryC`  - the raw C FFI module (a DYNAMIC framework xcframework,
//     produced by scripts/apple/build_engine.sh). It is self contained:
//     CipherBird is linked in and its symbols are private.
//   - `Aviary`   - the ergonomic Swift wrapper (Node, interop, preload).
//
// Slices: iOS 15+ device (arm64), iOS simulator (arm64), macOS 12+ (arm64, x86_64).
//
// Usage from another package:
//     dependencies: [ .package(url: "https://github.com/Crdzbird/aviary", from: "2.0.0") ]
//     .product(name: "Aviary", package: "Aviary")
// then `import Aviary`.
import PackageDescription
import Foundation

// Remote consumers get the xcframeworks from a GitHub release by URL and
// checksum (written by scripts/apple/package_swift_release.sh). A local
// checkout sets AVIARY_LOCAL_XCFRAMEWORKS=1 to use the one
// scripts/apple/stage_swift.sh assembles in bridge/bindings/swift/Vendor. The manifest lives at the repository root
// because SwiftPM resolves git URL dependencies from there.
let releaseBase = "https://github.com/Crdzbird/aviary/releases/download/swift-v1.0.0"
let aviaryChecksum = "40ec76f1dfd6cd759900c49055de0ccb0788acd6002bbde6e67ddf8b2c3154ae"
let useLocal = ProcessInfo.processInfo.environment["AVIARY_LOCAL_XCFRAMEWORKS"] != nil

let aviaryBinary: Target = useLocal
    ? .binaryTarget(name: "AviaryC", path: "bridge/bindings/swift/Vendor/AviaryC.xcframework")
    : .binaryTarget(name: "AviaryC", url: "\(releaseBase)/AviaryC.xcframework.zip", checksum: aviaryChecksum)

let package = Package(
    name: "Aviary",
    platforms: [
        .iOS(.v15),
        .macOS(.v12),
    ],
    products: [
        .library(name: "Aviary", targets: ["Aviary"]),
        .library(name: "AviaryC", targets: ["AviaryC"]),
    ],
    dependencies: [],
    targets: [
        // The Aviary C ABI as a dynamic-framework binary target.
        aviaryBinary,
        // Ergonomic Swift wrapper.
        .target(
            name: "Aviary",
            dependencies: [
                "AviaryC",
            ],
            path: "bridge/bindings/swift/Sources/Aviary",
            resources: [
                .process("PrivacyInfo.xcprivacy"),
            ]
        ),
        // A tiny demo proving the bridge links + the preload path (macOS).
        .executableTarget(
            name: "AviaryDemo",
            dependencies: ["Aviary"],
            path: "bridge/bindings/swift/Sources/AviaryDemo"
        ),
    ]
)
