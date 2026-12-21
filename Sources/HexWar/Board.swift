import HexCore
import SwiftUI

struct Town: Identifiable {
  let id: Int32
  let name: String
  let rank: Int32
}

enum Board {
  static let brokenBridge: Image = {
    let rgba = Data(bytes: hw_broken_icon(), count: 96 * 96 * 4)
    let bitmap = CGImage(
      width: 96, height: 96, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: 384,
      space: CGColorSpaceCreateDeviceRGB(),
      bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.last.rawValue),
      provider: CGDataProvider(data: rgba as CFData)!, decode: nil,
      shouldInterpolate: true, intent: .defaultIntent)!
    return Image(decorative: bitmap, scale: 1)
  }()
  static let width = Int(hw_columns()), height = Int(hw_rows())
  static let root = sqrt(3.0)
  static let extent = CGPoint(x: root * (Double(width) - 0.5), y: 1.5 * Double(height - 1))
  static let towns = (0..<hw_sites()).map {
    Town(id: hw_site_hex($0), name: string(hw_site_name($0)), rank: hw_site_rank($0))
  }
  static let pixels: [UInt8] = {
    let count = hw_map_bytes(nil, 0)
    var image = [UInt8](repeating: 0, count: Int(count))
    hw_map_bytes(&image, count)
    return image
  }()
  static let bridges: [(Int32, Int32)] = {
    var b = [(Int32, Int32)]()
    for i in 0..<(width * height) {
      let m = pixels[i * 4 + 2] & pixels[i * 4 + 3] & 7
      if m > 0 {
        for k in 0..<3 where (m & (1 << k)) != 0 {
          b.append((Int32(i), hw_neighbor(Int32(i), Int32(k))))
        }
      }
    }
    return b
  }()
  static func point(_ cell: Int32) -> CGPoint {
    let i = Int(cell)
    let r = i / width
    return CGPoint(x: (Double(i % width) + Double(r % 2) * 0.5) * root, y: Double(r) * 1.5)
  }
  static func label(_ i: Int32) -> String {
    let name = string(hw_place(i))
    return name.isEmpty ? ref(i) : name
  }
  static func ref(_ i: Int32) -> String {
    String(format: "%03d·%03d", Int(i) % width + 1, Int(i) / width + 1)
  }
  static func terrain(_ i: Int32) -> String {
    let key = String(UnicodeScalar(UInt8(hw_terrain(i))))
    return [
      "p": "Open ground", "f": "Forest", "m": "Mountains", "h": "Hills", "w": "Marsh",
      "a": "High peaks", "c": "Coast", "o": "Ocean", "s": "Sea", "l": "Lake", "d": "Desert",
    ][key] ?? ""
  }
  static func pick(_ p: CGPoint) -> Int32 {
    let base = Int((p.y / 1.5).rounded())
    for row in base - 1...base + 1 where row >= 0 && row < height {
      let col = Int((p.x / root - Double(row % 2) * 0.5).rounded())
      if col < 0 || col >= width { continue }
      let i = Int32(row * width + col)
      let c = point(i)
      let dx = abs(p.x - c.x)
      if dx <= root / 2 && abs(p.y - c.y) + dx / root <= 1 { return i }
    }
    return -1
  }
}

struct Camera {
  var center = CGPoint(x: 320, y: 120)
  var radius: Double = 30
  func screen(_ cell: Int32, _ size: CGSize) -> CGPoint {
    let p = Board.point(cell)
    return CGPoint(
      x: size.width / 2 + (p.x - center.x) * radius, y: size.height / 2 + (p.y - center.y) * radius)
  }
  func world(_ p: CGPoint, _ size: CGSize) -> CGPoint {
    CGPoint(
      x: center.x + (p.x - size.width / 2) / radius, y: center.y + (p.y - size.height / 2) / radius)
  }
  mutating func clamp() {
    center.x = max(0, min(Board.extent.x, center.x))
    center.y = max(0, min(Board.extent.y, center.y))
  }
  mutating func zoom(_ factor: Double, at anchor: CGPoint, in size: CGSize) {
    let before = world(anchor, size)
    radius = max(0.55, min(96, radius * factor))
    let after = world(anchor, size)
    center.x += before.x - after.x
    center.y += before.y - after.y
    clamp()
  }
  mutating func pan(_ dx: Double, _ dy: Double) {
    center.x -= dx / radius
    center.y -= dy / radius
    clamp()
  }
  mutating func fit(_ positions: [Int32], _ size: CGSize, padding: Double) {
    let pts = positions.map(Board.point)
    let xs = pts.map(\.x)
    let ys = pts.map(\.y)
    guard let l = xs.min(), let r = xs.max(), let t = ys.min(), let b = ys.max() else { return }
    center = CGPoint(x: (l + r) / 2, y: (t + b) / 2)
    radius = max(
      0.55, min(75, min(size.width / (r - l + 3), size.height / (b - t + 3)) * (1 - padding)))
  }
}
