// swift-tools-version: 5.9
import PackageDescription
let package = Package(
    name: "HexWar",
    platforms: [.macOS(.v14)],
    products: [
        .library(name: "HexCore", targets: ["HexCore"]),
        .executable(name: "HexWar", targets: ["HexWar"]),
        .executable(name: "hexsim", targets: ["HexSim"])
    ],
    targets: [
        .target(name: "HexCore"),
        .executableTarget(name: "HexSim", dependencies: ["HexCore"]),
        .executableTarget(name: "HexWar", dependencies: ["HexCore"]),
        .testTarget(name: "HexCoreTests", dependencies: ["HexCore", "HexWar"], path: "tests/HexCoreTests")
    ],
    cLanguageStandard: .c11
)
