import HexCore
import SwiftUI

extension Color {
  static let paper = Color(red: 0.973, green: 0.952, blue: 0.885)
  static let ink = Color(red: 0.09, green: 0.20, blue: 0.21)
  static let brass = Color(red: 0.98, green: 0.79, blue: 0.43)
  static let army = Color(red: 0.07, green: 0.31, blue: 0.49)
  static let rust = Color(red: 0.62, green: 0.20, blue: 0.13)
  static let ford = Color(red: 0.41, green: 0.27, blue: 0.53)
}

struct MapInput: NSViewRepresentable {
  let point: (CGPoint) -> Void
  let hover: (CGPoint?) -> Void
  let pan: (Double, Double) -> Void
  let zoom: (Double, CGPoint) -> Void
  final class Surface: NSView {
    var input: MapInput?
    var start: CGPoint?
    var previous: CGPoint?
    var moved = false
    override var isFlipped: Bool { true }
    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }
    override func updateTrackingAreas() {
      super.updateTrackingAreas()
      trackingAreas.forEach(removeTrackingArea)
      addTrackingArea(
        NSTrackingArea(
          rect: .zero,
          options: [.inVisibleRect, .activeInKeyWindow, .mouseMoved, .mouseEnteredAndExited],
          owner: self))
    }
    func location(_ e: NSEvent) -> CGPoint { convert(e.locationInWindow, from: nil) }
    override func mouseDown(with e: NSEvent) {
      start = location(e)
      previous = start
      moved = false
    }
    override func mouseDragged(with e: NSEvent) {
      guard let start, let previous else { return }
      let p = location(e)
      if !moved && hypot(p.x - start.x, p.y - start.y) < 3 { return }
      moved = true
      input?.pan(p.x - previous.x, p.y - previous.y)
      self.previous = p
    }
    override func mouseUp(with e: NSEvent) {
      if !moved { input?.point(location(e)) }
      previous = nil
      start = nil
    }
    override func mouseMoved(with e: NSEvent) { input?.hover(location(e)) }
    override func mouseExited(with e: NSEvent) { input?.hover(nil) }
    override func magnify(with e: NSEvent) { input?.zoom(1 + e.magnification, location(e)) }
    override func scrollWheel(with e: NSEvent) {
      if e.hasPreciseScrollingDeltas && !e.modifierFlags.contains(.command) {
        input?.pan(e.scrollingDeltaX, e.scrollingDeltaY)
      } else {
        let f = e.hasPreciseScrollingDeltas ? 0.013 : 0.14
        input?.zoom(exp(max(-0.7, min(0.7, e.scrollingDeltaY * f))), location(e))
      }
    }
  }
  func makeNSView(context: Context) -> Surface { Surface() }
  func updateNSView(_ view: Surface, context: Context) { view.input = self }
}

@MainActor
struct BattleMap: View {
  @ObservedObject var s: Session
  let renderer: TerrainRenderer
  @State private var hover: Int32 = -1
  @State private var key = false
  private func zoom(_ factor: Double) {
    let size = s.viewport
    s.camera.zoom(factor, at: CGPoint(x: size.width / 2, y: size.height / 2), in: size)
  }
  @ViewBuilder
  private var movementKey: some View {
    if let u = s.actor, s.orders.contains(where: { $0.kind == HW_MOVE || $0.kind == HW_BRIDGE }) {
      VStack(spacing: 4) {
        if let m = s.orders.first(where: { $0.kind == HW_MOVE && $0.hex == hover }) {
          if m.isFord {
            let turns = (m.value / 2 + u.allowance - 1) / u.allowance
            Text("\(m.movementLabel) MP · \(turns) turns · \(m.value/2-3) terrain + 3 river")
          } else {
            Text("\(m.movementLabel) / \(u.allowance) MP · \(m.roadSteps) road + \(m.route.count-Int(m.roadSteps)) off-road")
          }
        } else {
          Text("\(u.allowance) MP · Up to \(u.allowance*2) road or \(u.allowance) field hexes")
        }
        HStack(spacing: 6) {
          Circle().fill(Color.brass).frame(width: 10, height: 10)
          Text("Road · ½ MP")
          Circle().fill(Color.army).stroke(Color.brass, lineWidth: 2).frame(width: 10, height: 10)
          Text("Mixed")
          Circle().fill(Color.army).stroke(.white, lineWidth: 1).frame(width: 10, height: 10)
          Text("Field · 1 MP")
          Circle().fill(Color.ford).stroke(.white, lineWidth: 1).frame(width: 10, height: 10)
          Text("River +3")
        }.font(.caption)
        if s.orders.contains(where: { $0.kind == HW_BRIDGE }) {
          Label("Blow bridge    ·    + Repair    ·    One order", systemImage: "scissors")
            .font(.caption.bold())
        }
      }.font(.callout.bold()).padding(.horizontal, 15).padding(.vertical, 9)
        .foregroundStyle(Color.paper).background(Color.ink, in: RoundedRectangle(cornerRadius: 7))
        .shadow(radius: 2, y: 1).frame(
          maxWidth: .infinity, maxHeight: .infinity, alignment: .bottom
        )
        .padding(.bottom, 16).allowsHitTesting(false)
    }
  }
  @ViewBuilder
  private func bridgeButtons(_ size: CGSize) -> some View {
    if let u = s.actor, s.camera.radius >= 26 {
      let a = s.camera.screen(u.pos, size)
      ForEach(s.orders.filter { $0.kind == HW_BRIDGE }, id: \.hex) { order in
        let b = s.camera.screen(order.hex, size)
        let repair = order.value != 0
        let offset = repair ? max(23, s.camera.radius * 0.48) : 0
        let angle = atan2(b.y - a.y, b.x - a.x)
        let title = order.bridgeAction + " toward " + Board.label(order.hex) + " · one order"
        Button { s.issue(order) } label: {
          Image(systemName: repair ? "plus" : "scissors")
            .font(.system(size: 15, weight: .bold)).foregroundStyle(.white)
            .frame(width: 30, height: 30)
            .background(repair ? Color(red: 0.09, green: 0.38, blue: 0.27) : .rust, in: Circle())
            .overlay(Circle().stroke(Color.paper, lineWidth: 2))
            .shadow(radius: 2, y: 1).contentShape(Circle())
        }.buttonStyle(.plain).help(title).accessibilityLabel(title)
          .position(x: (a.x+b.x)/2 + offset * sin(angle), y: (a.y+b.y)/2 - offset * cos(angle))
      }
    }
  }
  private var status: String {
    let i = hover < 0 ? s.selected : hover
    if i < 0 { return "Drag to pan   ·   Pinch or scroll to zoom   ·   Select a regiment" }
    let m = s.orders.first { $0.hex == i && ($0.kind == HW_MOVE || $0.kind == HW_ATTACK) }
    let route =
      m.map {
        $0.kind == HW_MOVE
          ? "   ·   Move cost \($0.movementLabel) MP" : "   ·   Attack for \($0.value)"
      } ?? ""
    let broken = (0..<6).contains { hw_broken(s.game, i, hw_neighbor(i, Int32($0))) != 0 }
    let bridge =
      broken ? "   ·   Demolished bridge" : (hw_roads(i) & hw_rivers(i)) != 0 ? "   ·   Bridge" : ""
    return [Board.ref(i), string(hw_place(i)), string(hw_country(i)), Board.terrain(i)].filter {
      !$0.isEmpty
    }.joined(separator: "   ·   ") + bridge + route
  }
  var body: some View {
    VStack(spacing: 0) {
      GeometryReader { geo in
        let size = geo.size
        ZStack {
          Terrain(camera: s.camera, renderer: renderer)
          Canvas { context, size in
            paint(&context, size)
          }.allowsHitTesting(false)
          MapInput(
            point: { s.click(Board.pick(s.camera.world($0, size))) },
            hover: { hover = $0.map { Board.pick(s.camera.world($0, size)) } ?? -1 },
            pan: { s.camera.pan($0, $1) }, zoom: { s.camera.zoom($0, at: $1, in: size) })
          bridgeButtons(size)
          movementKey
          if s.scene.west {
            HStack(spacing: 0) {
              ForEach(["Front", "Saar", "Normandy", "South", "Rhine"], id: \.self) { region in
                Button(region) {
                  guard
                    let city = [
                      "Saar": "Saarbrücken", "Normandy": "Bayeux", "South": "Marseille",
                      "Rhine": "Cologne",
                    ][region],
                    let loc = Board.towns.first(where: { $0.name == city })
                  else {
                    s.fit()
                    return
                  }
                  s.camera.center = Board.point(loc.id)
                  s.camera.radius = region == "South" ? 10 : region == "Saar" ? 25 : 16
                }.buttonStyle(.plain).bold().padding(.horizontal, 11).padding(.vertical, 9)
                if region != "Rhine" { Divider().frame(height: 19) }
              }
            }.background(Color.paper, in: RoundedRectangle(cornerRadius: 6)).shadow(radius: 3, y: 1)
              .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading).padding(16)
          }
          VStack(spacing: 0) {
            mapButton("plus", "Zoom in") { zoom(1.4) }
            mapButton("minus", "Zoom out") { zoom(1 / 1.4) }
            mapButton("scope", "Center on units") { s.fit() }
            mapButton("arrow.up.left.and.arrow.down.right", "Entire theatre") {
              s.camera.fit([0, Int32(Board.width * Board.height - 1)], size, padding: 0.025)
            }
          }.background(Color.paper, in: RoundedRectangle(cornerRadius: 7)).shadow(radius: 3, y: 1)
            .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topTrailing).padding(16)
          VStack(alignment: .leading, spacing: 7) {
            if key {
              Label(s.scene.west ? "Allies" : "Friendly regiment", systemImage: "rectangle.fill")
                .foregroundStyle(Color.army)
              Label(s.scene.west ? "Axis" : "Opposing regiment", systemImage: "rectangle.fill")
                .foregroundStyle(Color.rust)
              Label("Objective", systemImage: "hexagon.fill").foregroundStyle(Color.orange)
              Label("Road", systemImage: "point.topleft.down.to.point.bottomright.curvepath")
                .foregroundStyle(Color.brown)
              Label("River", systemImage: "water.waves").foregroundStyle(Color.army)
              HStack {
                Board.brokenBridge.resizable().frame(width: 24, height: 24)
                Text("Blown bridge")
              }
              Text("5 mi corner to corner").bold()
            }
            Button(key ? "Hide key" : "Map key") { key.toggle() }.buttonStyle(.plain).bold()
          }.padding(11).background(Color.paper, in: RoundedRectangle(cornerRadius: 6)).shadow(
            radius: 2, y: 1
          )
          .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .bottomTrailing).padding(16)
        }
        .clipped()
        .onAppear {
          s.viewport = size
          s.fit()
        }
        .onChange(of: size) { _, v in s.viewport = v }
      }
      HStack {
        Text(status).lineLimit(1)
        Spacer()
        Text("\(s.scene.sea ? "SEA" : "LAND")  /  4.33 MI PER STEP").foregroundStyle(Color.brass)
      }.font(.system(size: 11, weight: .medium, design: .monospaced))
        .padding(.horizontal, 14).frame(height: 32).foregroundStyle(Color.paper).background(
          Color.ink)
    }
  }
  private func mapButton(_ name: String, _ tip: String, action: @escaping () -> Void) -> some View {
    Button(action: action) {
      Image(systemName: name).frame(width: 38, height: 36).contentShape(Rectangle())
    }
    .buttonStyle(.plain).help(tip).accessibilityLabel(tip)
  }
  private func paint(_ c: inout GraphicsContext, _ sz: CGSize) {
    let cam = s.camera
    let z = cam.radius
    func xy(_ i: Int32) -> CGPoint { cam.screen(i, sz) }
    let visible = CGRect(origin: .zero, size: sz).insetBy(dx: -95, dy: -76)
    func mark(_ i: Int32, _ color: Color, _ width: Double, _ opacity: Double = 0.13) {
      let p = xy(i)
      let r = z * 0.95
      var path = Path()
      for k in 0..<6 {
        let a = Double(k) * Double.pi / 3
        let v = CGPoint(x: p.x + r * sin(a), y: p.y - r * cos(a))
        if k == 0 { path.move(to: v) } else { path.addLine(to: v) }
      }
      path.closeSubpath()
      c.fill(path, with: .color(color.opacity(opacity)))
      c.stroke(path, with: .color(color), lineWidth: width)
    }
    func label(_ str: String, _ pt: CGPoint, _ size: Double, _ ink: Color, _ bg: Color? = nil) {
      let msg = c.resolve(Text(str).font(.system(size: size, weight: .bold)).foregroundColor(ink))
      let measured = msg.measure(in: CGSize(width: 500, height: 100))
      if let bg {
        let box = CGRect(
          x: pt.x - measured.width / 2 - 3, y: pt.y - measured.height / 2 - 1,
          width: measured.width + 6, height: measured.height + 2)
        c.fill(Path(roundedRect: box, cornerRadius: 2), with: .color(bg))
      }
      c.draw(msg, at: pt)
    }
    func dot(_ p: CGPoint, _ radius: Double, _ color: Color) {
      let circle = Path(
        ellipseIn: CGRect(x: p.x - radius, y: p.y - radius, width: 2 * radius, height: 2 * radius))
      c.fill(circle, with: .color(color))
      c.stroke(circle, with: .color(Color.paper), lineWidth: 1.25)
    }
    func trace(_ cells: [Int32], _ sea: Bool) {
      if cells.count < 2 { return }
      var path = Path()
      path.move(to: xy(cells[0]))
      for i in cells.dropFirst() { path.addLine(to: xy(i)) }
      c.stroke(path, with: .color(.paper), lineWidth: sea ? 3 : 6)
      c.stroke(
        path, with: .color(.army),
        style: StrokeStyle(lineWidth: sea ? 2 : 3, dash: sea ? [6, 5] : []))
    }
    let occupied = Set(s.living.map(\.pos) + s.objectives.map(\.pos))
    if z > 2 {
      var labels = [CGRect]()
      for t in Board.towns
      where !occupied.contains(t.id) && (z > 13 || t.rank > 0 && z > 5 || t.rank == 2) {
        let p = xy(t.id)
        if !visible.contains(p) { continue }
        let r = t.rank == 2 ? 7.0 : t.rank == 1 ? 5.0 : 2.7
        dot(p, r, t.rank > 0 ? .rust : .ink)
        if t.rank == 2 { label("★", p, 9, .paper) }
        let fs = min(19.0, max(11, z * 0.32)) + Double(t.rank)
        let pt = CGPoint(x: p.x, y: p.y - r - fs * 0.78)
        let box = CGRect(
          x: pt.x - Double(t.name.count) * fs * 0.3, y: pt.y - fs * 0.58,
          width: Double(t.name.count) * fs * 0.6, height: fs * 1.16)
        if !labels.contains(where: { $0.intersects(box) }) {
          label(t.name, pt, fs, t.rank == 2 ? .rust : .ink, .paper.opacity(0.9))
          labels.append(box)
        }
      }
    }
    for o in s.orders {
      if o.kind == HW_MOVE {
        mark(o.hex, o.isFord ? .ford : Int(o.roadSteps) == o.route.count ? Color.brown : .army, 1.6, 0.22)
      }
      if o.kind == HW_ATTACK { mark(o.hex, .rust, 4, 0.22) }
    }
    for g in s.objectives {
      mark(g.pos, .brown, 5)
      mark(g.pos, .brass, 3, 0.27)
      if z < 15 {
        dot(xy(g.pos), 7, .orange)
        if s.scene.west { dot(xy(g.pos), 5, g.neutral ? .gray : g.lost ? .rust : .army) }
      }
    }
    if s.selected >= 0 && !s.scene.sea {
      mark(s.selected, .ink, 5)
      mark(s.selected, .white, 2)
    }
    if hover >= 0 && z > 6 { mark(hover, .ink, 1, 0.05) }
    if z >= 9 {
      for (a, b) in Board.bridges {
        let u = xy(a)
        let v = xy(b)
        if !visible.contains(u) { continue }
        let p = CGPoint(x: (u.x + v.x) / 2, y: (u.y + v.y) / 2)
        if hw_broken(s.game, a, b) == 0 {
          var bridge = c
          bridge.translateBy(x: p.x, y: p.y)
          bridge.rotate(by: .radians(atan2(v.y - u.y, v.x - u.x)))
          let r = max(5, z * 0.29)
          for d in [-1.0, 1.0] {
            var bar = Path()
            bar.move(to: CGPoint(x: -r, y: d * 0.9 * r))
            bar.addLine(to: CGPoint(x: -r * 0.62, y: d * r * 0.57))
            bar.addLine(to: CGPoint(x: r * 0.62, y: d * r * 0.57))
            bar.addLine(to: CGPoint(x: r, y: d * 0.9 * r))
            bridge.stroke(bar, with: .color(.paper), lineWidth: max(3, z * 0.14))
            bridge.stroke(bar, with: .color(.ink), lineWidth: max(1.6, z * 0.075))
          }
        }
      }
    }
    if let o = s.orders.first(where: { $0.hex == hover && $0.kind == HW_MOVE }) {
      trace([s.selected] + o.route, false)
    }

    for u in s.living where u.data.remaining > 0 { trace(s.route(u), true) }
    if s.selected < 0 && z >= (s.scene.west ? 6 : 18) && !s.scene.sea {
      for u in s.units where s.formation < 0 || u.group == s.formation {
        let points = s.trail(u).map(xy)
        guard points.count > 1 else { continue }
        let color: Color = u.enemy ? .rust : .army
        var path = Path()
        path.addLines(points)
        c.stroke(path, with: .color(.paper), lineWidth: z * 0.135)
        c.stroke(path, with: .color(color), lineWidth: z * 0.075)
        let a = points[points.count - 2]
        let b = points[points.count - 1]
        var arrow = c
        arrow.translateBy(x: (a.x + b.x) / 2, y: (a.y + b.y) / 2)
        arrow.rotate(by: .radians(atan2(b.y - a.y, b.x - a.x)))
        var head = Path()
        head.addLines([
          CGPoint(x: z * 0.20, y: 0), CGPoint(x: -z * 0.14, y: -z * 0.16),
          CGPoint(x: -z * 0.14, y: z * 0.16),
        ])
        head.closeSubpath()
        arrow.stroke(head, with: .color(.paper), lineWidth: z * 0.06)
        arrow.fill(head, with: .color(color))
      }
    }
    for u in s.living {
      let p = xy(u.pos)
      if !visible.contains(p) { continue }
      let fill: Color =
        u.neutral || (u.data.spent == 1 && !s.scene.sea) ? .gray : u.enemy ? .rust : .army
      if z < 19 {
        dot(
          p, s.scene.sea ? 10 : 5,
          s.formation >= 0 && u.group != s.formation ? fill.opacity(0.32) : fill)
        if s.scene.sea { label(String(u.id + 1), p, 12, .white) }
        continue
      }
      let r = min(59, z)
      let box = CGRect(x: p.x - r * 0.61, y: p.y - r * 0.52, width: r * 1.22, height: r * 0.91)
      var tile = c
      if s.formation >= 0 && u.group != s.formation { tile.opacity = 0.4 }
      let frame = Path(roundedRect: box, cornerRadius: 2)
      tile.fill(frame, with: .color(fill))
      tile.stroke(frame, with: .color(.ink), lineWidth: 2)
      tile.stroke(Path(box.insetBy(dx: 2, dy: 2)), with: .color(.paper), lineWidth: 1)
      let sym = CGRect(x: p.x - r * 0.43, y: p.y - r * 0.21, width: r * 0.46, height: r * 0.30)
      var icon = Path(sym)
      icon.move(to: CGPoint(x: sym.minX, y: sym.maxY))
      icon.addLine(to: CGPoint(x: sym.maxX, y: sym.minY))
      if u.data.role != HW_CAVALRY {
        icon.move(to: sym.origin)
        icon.addLine(to: CGPoint(x: sym.maxX, y: sym.maxY))
      }
      if u.data.role == HW_ARMOR { icon = Path(ellipseIn: sym) }
      tile.stroke(icon, with: .color(.paper), lineWidth: max(1, r * 0.035))
      let hp = tile.resolve(
        Text(String(u.data.hp)).bold().font(.system(size: max(11, r * 0.42))).foregroundColor(
          Color.paper))
      tile.draw(hp, at: CGPoint(x: p.x + r * 0.29, y: p.y - r * 0.065))
      for k in 0..<3 {
        let rect = CGRect(
          x: p.x + r * (Double(k) * 0.31 - 0.445), y: p.y + r * 0.19, width: r * 0.26,
          height: r * 0.07)
        tile.fill(Path(rect), with: .color(k < Int((u.data.hp + 1) / 2) ? .paper : .ink))
      }
      if z >= 26 {
        let badge = tile.resolve(
          Text(u.badge).bold().font(.system(size: max(8, r * 0.22))).foregroundColor(.white))
        let pt = CGPoint(x: p.x - r * 0.19, y: box.minY + r * 0.062)
        let bounds = CGRect(
          x: pt.x - r * 0.33, y: pt.y - r * 0.15, width: r * 0.66, height: r * 0.30)
        tile.fill(Path(roundedRect: bounds, cornerRadius: 2), with: .color(fill))
        tile.draw(badge, at: pt)
        if u.maximum > 6 {
          label(u.maximum == 8 ? "★★" : "★", CGPoint(x: p.x + r * 0.32, y: pt.y), max(9, r * 0.23), .brass)
        }
      }
    }
    for o in s.orders where o.kind == HW_MOVE && z >= 12 {
      let p = xy(o.hex)
      let r = max(8.5, z * 0.265)
      let pure = Int(o.roadSteps) == o.route.count
      if o.roadSteps > 0 {
        let disk = Path(ellipseIn: CGRect(x: p.x - r, y: p.y - r, width: 2 * r, height: 2 * r))
        c.fill(disk, with: .color(pure ? .brass : .army))
        c.stroke(disk, with: .color(pure ? .ink : .brass), lineWidth: pure ? 1.2 : 2.3)
      } else {
        dot(p, r, o.isFord ? .ford : .army)
      }
      label(o.movementLabel, p, max(10, z * 0.30), pure ? .ink : .white)
    }
    if s.scene.west && z >= 2.5 && z < 20 {
      var placed = [CGRect]()
      for goal in s.objectives {
        let p = xy(goal.pos)
        let pt = CGPoint(x: p.x, y: p.y - 15)
        let box = CGRect(x: pt.x - 32, y: pt.y - 9, width: 64, height: 18)
        guard visible.contains(pt), !placed.contains(where: { $0.intersects(box) }) else {
          continue
        }
        placed.append(box)
        label(
          goal.name, pt, 10, goal.neutral ? .ink : goal.lost ? .rust : .army, .paper.opacity(0.93))
      }
    }
    for i in occupied {
      let name = string(hw_place(i))
      if !name.isEmpty && (z >= 20 || s.scene.sea) {
        let pos = xy(i)
        let isGoal = s.objectives.contains { $0.pos == i }
        let pt = CGPoint(x: pos.x, y: pos.y + (z < 20 ? 19 : min(59, z) * 0.44 + 8))
        label(name, pt, min(14, max(10, z * 0.21)), .ink, isGoal ? .brass : .paper)
      }
    }
    if hw_broken_count(s.game) > 0 {
      let size = max(z >= 14 ? 23 : 14, z * 0.76)
      for (a, b) in Board.bridges where hw_broken(s.game, a, b) > 0 {
        let u = xy(a), v = xy(b)
        let bounds = CGRect(x: (u.x + v.x - size)/2, y: (u.y + v.y - size)/2, width: size, height: size)
        if visible.intersects(bounds) { c.draw(Board.brokenBridge, in: bounds) }
      }
    }
  }
}
