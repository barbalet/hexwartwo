import Foundation
import HexCore
import SwiftUI

func string(_ c: UnsafePointer<CChar>?) -> String {
  c.map { String(cString: $0) } ?? ""
}

extension HWOrder {
  var isFord: Bool { kind == HW_MOVE && value > 6 }
  var bridgeAction: String { value == 0 ? "Blow bridge" : "Repair bridge" }
  var route: [Int32] { [via.0, via.1, via.2, via.3, via.4, hex].filter { $0 >= 0 } }
  var movementLabel: String {
    let whole = value / 2
    return (whole > 0 ? String(whole) : "") + (value % 2 == 0 ? "" : "½")
  }
}
struct Regiment: Identifiable {
  let id: Int32
  let name: String
  let data: HWUnit
  var pos: Int32 { data.pos }
  var enemy: Bool { data.enemy != 0 }
  let allowance: Int32
  let ready: Bool
  let neutral: Bool
  let survived: Int32
  let maximum: Int32
  var group: Int32 { data.group }
  var badge: String { string(hw_badge(group)) }
  var command: String { string(hw_command(group)) }
  var formation: String { string(hw_group_name(group)) }
  var role: String { string(hw_role_name(data.role)) }
}

struct Destination: Identifiable {
  let id: Int32
  let pos: Int32
  let lost: Bool
  let neutral: Bool
  var name: String { string(hw_place(pos)) }
}

struct Scenario: Identifiable {
  let id: Int32
  var series: Bool { id == -1 }
  var title: String { series ? "Linked battles" : string(hw_title(id)) }
  var west: Bool { hw_campaign(id) != 0 }
  var sea: Bool { hw_speed(id) > 0 }
  var side: String { string(hw_side(id, 0)) }
  var foe: String { string(hw_side(id, 1)) }
  var start: String { string(hw_date(id)) }
  var turns: Int32 { hw_limit(id) }
  var required: Int32 { hw_required(id) }
  static let all = (0..<hw_scenarios()).map(Scenario.init) + [Scenario(id: -1)]
}

struct SavedOrder: Codable {
  let kind, unit, hex: Int32
}

private struct SavedSeries: Codable {
  let origin: Int32
  let orders: [SavedOrder]
  let digest: UInt32
}

@MainActor
final class Session: ObservableObject {
  let game = hw_create()!
  @Published private(set) var scene = Scenario(id: 0)
  @Published private(set) var units = [Regiment]()
  @Published private(set) var objectives = [Destination]()
  @Published private(set) var orders = [HWOrder]()
  @Published private(set) var selected: Int32 = -1
  @Published var formation: Int32 = -1
  @Published var policy = 0
  @Published private(set) var controllers = [-1, 0]
  var active: Int { Int(hw_active(game)) }
  var activeName: String { active == 0 ? "Allies" : "Axis" }
  var computer: Bool { scene.west && controllers[active] >= 0 }
  var phase: String { string(hw_phase(game)) }
  var brief: String { string(hw_brief(game)) }
  var priority: Int32 { hw_plan(game, Int32(active)) }
  func control(_ side: Int, _ value: Int) {
    automatic = false
    controllers[side] = value
    if persistence { UserDefaults.standard.set(controllers, forKey: "hexwartwo.controllers") }
    choose(-1)
  }
  func changePlan() {
    guard !computer else { return }
    let before = priority
    apply(Int32(HW_PLAN), 1 - priority, 0)
    notice = priority == before ? "One change per turn. Undo to revise." : ""
  }
  @Published var automatic = false
  @Published var secondsPerSide = 0.8
  private var origin: Int32 = 0
  private let seriesKey = "hexwartwo.battles.v1"
  var battle: Int32 { hw_battle(game) }
  var atEnd: Bool { battle == hw_battles() - 1 && result != 0 }
  var interval: Double {
    if !scene.series { return scene.west ? 0.33 : 1.2 }
    if result != 0 { return max(0.62, secondsPerSide * 2.4) }
    if turn == 1 { return max(0.35, secondsPerSide * 1.5) }
    return secondsPerSide
  }
  @Published var camera = Camera()
  @Published var viewport = CGSize(width: 1024, height: 760)
  @Published var notice = ""
  private var trails = [Int32: [Int32]]()
  private var transport = [Int32: [Int32]]()
  private var history = [SavedOrder]()
  private let persistence: Bool
  private var storageKey: String { (scene.sea ? "hexwartwo.v2." : "hexwartwo.v3.") + string(hw_id(scene.id)) }
  var turn: Int32 { hw_turn(game) }
  var result: Int32 { hw_result(game) }
  var held: Int32 { hw_held(game) }
  var canUndo: Bool { hw_can_undo(game) != 0 }
  var actor: Regiment? { units.first { $0.pos == selected && $0.data.hp > 0 } }
  var living: [Regiment] { units.filter { $0.data.hp > 0 } }
  var groups: [Int32] { Set(living.map(\.group)).sorted() }
  var reports: [String] {
    (0..<hw_report_count(game)).reversed().map { string(hw_report(game, $0)) }
  }
  var date: String {
    if scene.series { return string(hw_period(battle)) }
    let f = DateFormatter()
    f.locale = Locale(identifier: "en_US_POSIX")
    f.timeZone = TimeZone(secondsFromGMT: 0)
    if scene.west {
      f.dateFormat = "yyyyMMdd"
      guard let d = f.date(from: String(hw_calendar(game))) else { return scene.start }
      f.dateFormat = "d MMM yyyy"
      return f.string(from: d)
    }
    f.dateFormat = "yyyy-MM-dd"
    guard let d = f.date(from: scene.start) else { return scene.start }
    f.dateFormat = "d MMM yyyy"
    return f.string(from: d.addingTimeInterval(Double(turn - 1) * 86400))
  }
  init(persist: Bool = true) {
    persistence = persist
    if persist, let saved = UserDefaults.standard.array(forKey: "hexwartwo.controllers") as? [Int],
      saved.count == 2, saved.allSatisfy({ (-1...2).contains($0) })
    {
      controllers = saved
    }
    start(persist ? (Scenario.all.first(where: { $0.west })?.id ?? 0) : 0)
  }
  deinit { hw_destroy(game) }
  func start(_ n: Int32, fresh: Bool = false) {
    if n == -1 {
      if !fresh, persistence, let data = UserDefaults.standard.data(forKey: seriesKey),
        let saved = try? JSONDecoder().decode(SavedSeries.self, from: data),
        loadBattle(saved.origin, orders: saved.orders, digest: saved.digest) {
        automatic = !atEnd
      } else {
        seekBattle(0, watch: true)
      }
      return
    }
    guard hw_start(game, n) != 0 else { return }
    automatic = false
    scene = Scenario(id: n)
    formation = -1
    history = []
    notice = ""
    if !fresh, persistence, let data = UserDefaults.standard.data(forKey: storageKey),
      let saved = try? JSONDecoder().decode([SavedOrder].self, from: data), saved.count < 90000
    {
      for a in saved {
        if hw_apply(game, a.kind, a.unit, a.hex) == 0 {
          hw_start(game, n)
          history = []
          break
        }
        history.append(a)
      }
    }
    refresh()
    fit()
  }
  @discardableResult
  private func loadBattle(_ n: Int32, orders saved: [SavedOrder], digest: UInt32? = nil) -> Bool {
    guard saved.count < 90000, hw_battle_seek(game, n) != 0 else { return false }
    for a in saved {
      guard hw_apply(game, a.kind, a.unit, a.hex) != 0 else { return false }
    }
    if let digest, digest != hw_digest(game) { return false }
    scene = Scenario(id: -1)
    origin = n
    history = saved
    notice = ""
    formation = -1
    refresh()
    fit()
    return true
  }
  func seekBattle(_ n: Int32, watch: Bool) {
    if loadBattle(n, orders: []) { automatic = watch }
  }
  func replayBattle() {
    let last = history.lastIndex { $0.kind == HW_NEXT_BATTLE } ?? -1
    loadBattle(origin, orders: Array(history.prefix(last + 1)))
  }
  func nextBattle() {
    guard scene.series, !atEnd else { return }
    while result == 0 {
      guard hw_apply(game, Int32(HW_AUTO), 0, 0) != 0 else { return }
      history.append(SavedOrder(kind: Int32(HW_AUTO), unit: 0, hex: 0))
    }
    if hw_battle_next(game) != 0 {
      if battle % hw_operation_size() == 0 {
        origin = battle
        history = []
      } else {
        history.append(SavedOrder(kind: Int32(HW_NEXT_BATTLE), unit: 0, hex: 0))
      }
    }
    formation = -1
    refresh()
    fit()
  }
  private func refresh() {
    units = (0..<hw_count(game)).map {
      Regiment(
        id: $0, name: string(hw_name(game, $0)), data: hw_unit(game, $0).pointee,
        allowance: hw_allowance(game, $0), ready: hw_commandable(game, $0) > 0,
        neutral: hw_neutral(game, $0) > 0, survived: hw_survived(game, $0),
        maximum: hw_max_strength(game, $0))
    }
    objectives = (0..<hw_goal_count(game)).map {
      Destination(
        id: $0, pos: hw_goal(game, $0), lost: hw_lost(game, $0) != 0,
        neutral: hw_control(game, $0) < 0)
    }
    trails.removeAll()
    for u in units {
      trails[u.id] = (0..<7).map { hw_trail(game, u.id, Int32($0)) }.filter { $0 >= 0 }
    }
    transport.removeAll()
    for u in units where u.data.remaining > 0 {
      transport[u.id] = [u.pos] + (0..<u.data.remaining).map { hw_leg(game, u.id, $0) }
    }
    if !groups.contains(formation) { formation = -1 }
    if result != 0 && (!scene.series || atEnd) { automatic = false }
    selected = -1
    orders = []
    if persistence && scene.series {
      let saved = SavedSeries(origin: origin, orders: history, digest: hw_digest(game))
      if let data = try? JSONEncoder().encode(saved) {
        UserDefaults.standard.set(data, forKey: seriesKey)
      }
    } else if persistence, let data = try? JSONEncoder().encode(history) {
      UserDefaults.standard.set(data, forKey: storageKey)
    }
  }
  func issueFormation() {
    automatic = false
    notice = ""
    let count = history.count
    apply(Int32(HW_GROUP), formation, 0)
    if history.count == count { notice = "No useful moves or attacks for this formation." }
  }
  func trail(_ u: Regiment) -> [Int32] { trails[u.id] ?? [] }
  func route(_ u: Regiment) -> [Int32] { transport[u.id] ?? [] }
  func choose(_ pos: Int32) {
    automatic = false
    notice = ""
    selected = pos
    let id = hw_at(game, pos)
    orders = computer ? [] : (0..<hw_orders(game, id)).map { hw_option(game, $0).pointee }
    if let u = actor, formation != u.group { formation = -1 }
  }
  func click(_ pos: Int32) {
    if let o = orders.first(where: { $0.hex == pos && $0.kind != HW_BRIDGE }) {
      issue(o)
    } else {
      choose(pos == selected ? -1 : pos)
      if camera.radius < 44 && orders.contains(where: { $0.kind == HW_BRIDGE }) {
        camera.center = Board.point(pos)
        camera.radius = 44
      } else if camera.radius < 22 && orders.contains(where: { $0.kind == HW_MOVE }) {
        camera.center = Board.point(pos)
        camera.radius = max(24, min(39, viewport.width / 23, viewport.height / 22))
      }
    }
  }
  func issue(_ order: HWOrder) {
    guard let u = actor else { return }
    automatic = false
    apply(order.kind, u.id, order.hex)
    if order.kind == HW_BRIDGE {
      notice = (order.value == 0 ? "Bridge demolished" : "Bridge repaired") + " · Undo available"
    } else if units[Int(u.id)].data.fordLeft > 0 {
      notice = "River crossing started · \(units[Int(u.id)].data.fordLeft) MP remaining"
    }
  }
  private func apply(_ kind: Int32, _ id: Int32, _ p: Int32) {
    guard hw_apply(game, kind, id, p) > 0 else { return }
    history.append(SavedOrder(kind: kind, unit: id, hex: p))
    refresh()
  }
  func undo() {
    automatic = false
    notice = ""
    if hw_undo(game) > 0 {
      history.removeLast()
      refresh()
    }
  }
  func advance(auto: Bool) {
    if scene.series && auto && result != 0 { nextBattle(); return }
    let strategy = scene.series ? 0 : scene.west ? max(0, controllers[active]) : policy
    if !auto { automatic = false }
    apply(Int32(auto ? HW_AUTO : HW_END), auto ? Int32(strategy) : 0, 0)
    if scene.west {
      formation = -1
      notice = ""
      automatic = result == 0 && computer && (automatic || !auto)
    }
  }
  func simulate(finish: Bool) {
    guard scene.west, !controllers.contains(-1), result == 0 else { return }
    automatic = false
    formation = -1
    let initial = phase
    while result == 0 && (finish || phase == initial) {
      let action = SavedOrder(kind: Int32(HW_AUTO), unit: Int32(controllers[active]), hex: 0)
      if hw_apply(game, action.kind, action.unit, action.hex) == 0 { break }
      history.append(action)
    }
    refresh()
  }
  func fit() {
    if scene.west {
      camera.fit([Int32(133 + 349 * 31), Int32(269 + 349 * 139)], viewport, padding: 0.06)
      return
    }
    camera.fit(
      living.map(\.pos) + objectives.map(\.pos), viewport, padding: scene.sea ? 0.12 : 0.22)
  }
  func focus(_ group: Int32) {
    choose(-1)
    formation = group
    if group < 0 {
      fit()
      return
    }
    let list = living.filter { $0.group == group }
    camera.fit(list.map(\.pos), viewport, padding: 0.26)
    if let u = list.first(where: { $0.ready }) ?? list.first { choose(u.pos) }
  }
  func jump(_ p: Int32) {
    choose(p)
    camera.center = Board.point(p)
    camera.radius = max(camera.radius, 36)
  }
  func next() {
    var ready = living.filter(\.ready)
    if formation >= 0 && ready.contains(where: { $0.group == formation }) {
      ready = ready.filter { $0.group == formation }
    }
    if let u = ready.first(where: { $0.id > (actor?.id ?? -1) }) ?? ready.first {
      if scene.sea { choose(u.pos) } else { jump(u.pos) }
    }
  }
}
