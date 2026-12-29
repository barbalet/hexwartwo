import HexCore
import MetalKit
import XCTest

@testable import HexWar

final class HexCoreTests: XCTestCase {
  @MainActor
  func testLinkedBattles() {
    let s = Session(persist: false)
    s.start(-1)
    XCTAssertTrue(s.scene.series && s.automatic)
    XCTAssertEqual(s.battle, 0)
    s.nextBattle()
    XCTAssertTrue(s.units.contains { $0.survived == 1 })
    let before = hw_digest(s.game)
    s.advance(auto: true)
    s.replayBattle()
    XCTAssertEqual(hw_digest(s.game), before)
    s.seekBattle(1, watch: false)
    XCTAssertEqual(hw_digest(s.game), before)
    s.seekBattle(19, watch: true)
    s.nextBattle()
    XCTAssertEqual(s.battle, 20)
    XCTAssertTrue(s.units.allSatisfy { $0.survived == 0 && $0.maximum == 6 })
    s.seekBattle(hw_battles() - 1, watch: true)
    s.nextBattle()
    XCTAssertTrue(s.atEnd && !s.automatic)
    s.start(0, fresh: true)
    XCTAssertFalse(s.scene.series)
  }
  func testGrid() {
    XCTAssertEqual(Board.bridges.count, 426)
    XCTAssertEqual(Board.towns.count, 644)
    for p in 0..<(hw_columns() * hw_rows()) {
      XCTAssertEqual(Board.pick(Board.point(p)), p)
    }
    var cam = Camera()
    let size = CGSize(width: 900, height: 750)
    let a = CGPoint(x: 253, y: 446)
    let before = cam.world(a, size)
    cam.zoom(1.5, at: a, in: size)
    let after = cam.world(a, size)
    XCTAssertEqual(before.x, after.x, accuracy: 0.0001)
    XCTAssertEqual(before.y, after.y, accuracy: 0.0001)
  }

  @MainActor
  func testManualOrdersAndUndo() throws {
    let session = Session(persist: false)
    let origin = session.units[0].pos
    session.choose(origin)
    let bridge = try XCTUnwrap(session.orders.first { $0.kind == HW_BRIDGE })
    session.issue(bridge)
    XCTAssertEqual(hw_broken(session.game, bridge.hex, origin), 1)
    XCTAssertTrue(session.canUndo)
    session.undo()
    XCTAssertEqual(hw_broken(session.game, origin, bridge.hex), 0)
    session.choose(origin)
    let move = try XCTUnwrap(session.orders.first { $0.kind == HW_MOVE && !$0.isFord })
    session.click(move.hex)
    XCTAssertEqual(session.units[0].pos, move.hex)
    session.undo()
    XCTAssertEqual(session.units[0].pos, origin)
    session.focus(1)
    XCTAssertEqual(session.actor?.group, 1)
    let before = hw_digest(session.game)
    session.issueFormation()
    let spent = session.units.filter { $0.data.spent != 0 }
    XCTAssertFalse(spent.isEmpty)
    XCTAssertTrue(spent.allSatisfy { $0.group == 1 && session.trail($0).count >= 2 })
    XCTAssertEqual(session.turn, 1)
    XCTAssertTrue(session.canUndo)
    session.undo()
    XCTAssertEqual(hw_digest(session.game), before)
    XCTAssertTrue(session.units.allSatisfy { session.trail($0).isEmpty })
  }
  @MainActor
  func testRiverCrossing() throws {
    let s = Session(persist: false)
    s.start(try XCTUnwrap(Scenario.all.first(where: { $0.west })).id, fresh: true)
    s.control(0, -1)
    s.control(1, -1)
    let bank = s.units[5].pos
    s.choose(bank)
    let ford = try XCTUnwrap(s.orders.first { $0.isFord })
    XCTAssertEqual(ford.movementLabel, "4")
    s.click(ford.hex)
    XCTAssertEqual(s.units[5].pos, bank)
    XCTAssertEqual(s.units[5].data.fordLeft, 2)
    s.advance(auto: false)
    XCTAssertEqual(s.units[5].pos, bank)
    s.advance(auto: false)
    XCTAssertEqual(s.units[5].pos, ford.hex)
    XCTAssertEqual(s.units[5].data.fordLeft, 0)
    XCTAssertFalse(s.units[5].ready)
  }
  @MainActor
  func testAllScenarios() {
    let session = Session(persist: false)
    for n in 0..<hw_scenarios() {
      for p in [0, 1, 2] {
        session.start(n, fresh: true)
        session.policy = p
        if session.scene.west {
          session.control(0, p)
          session.control(1, p)
        }
        for _ in 0..<session.scene.turns where session.result == 0 {
          session.advance(auto: true)
          XCTAssertEqual(hw_validate(session.game), 1)
        }
        XCTAssertNotEqual(session.result, 0)
        if p == 0 { XCTAssertEqual(session.result, 1) }
        if p == 2 { XCTAssertEqual(session.result, -1) }
      }
    }
  }
  @MainActor
  func testWesternHandoffs() throws {
    let s = Session(persist: false)
    s.start(try XCTUnwrap(Scenario.all.first(where: { $0.west })).id, fresh: true)
    XCTAssertEqual(s.date, "3 Sep 1939")
    XCTAssertEqual(s.living.count, 67)
    XCTAssertEqual(s.living.filter(\.neutral).count, 9)
    XCTAssertEqual(s.held, 10)
    XCTAssertFalse(s.computer)
    s.advance(auto: false)
    XCTAssertTrue(s.computer && s.automatic)
    s.advance(auto: true)
    XCTAssertFalse(s.automatic)
    XCTAssertEqual(hw_calendar(s.game), 19_390_907)
    s.control(0, 0)
    s.control(1, -1)
    s.automatic = true
    s.advance(auto: true)
    XCTAssertFalse(s.automatic)
    XCTAssertEqual(s.active, 1)
    s.next()
    XCTAssertTrue(s.actor?.enemy == true)
    let move = try XCTUnwrap(s.orders.first { $0.kind == HW_MOVE })
    let before = hw_digest(s.game)
    s.issue(move)
    s.undo()
    XCTAssertEqual(before, hw_digest(s.game))
    s.control(1, 0)
    let phase = s.phase
    s.simulate(finish: false)
    XCTAssertNotEqual(s.phase, phase)
    s.simulate(finish: true)
    XCTAssertEqual(hw_calendar(s.game), 19_450_508)
    XCTAssertNotEqual(s.result, 0)
    XCTAssertEqual(hw_validate(s.game), 1)
  }
  @MainActor
  func testRoadMovement() throws {
    let s = Session(persist: false)
    s.start(try XCTUnwrap(Scenario.all.first(where: { $0.west })).id, fresh: true)
    for id in [0, 1] {
      let u = s.units[id]
      s.choose(u.pos)
      let road = try XCTUnwrap(
        s.orders.first { $0.kind == HW_MOVE && $0.roadSteps == u.allowance * 2 })
      XCTAssertEqual(road.value, u.allowance * 2)
      XCTAssertEqual(road.route.count, Int(u.allowance) * 2)
      XCTAssertTrue(
        s.orders.contains { $0.kind == HW_MOVE && $0.movementLabel == "½" && $0.roadSteps == 1 })
      XCTAssertTrue(
        s.orders.contains { $0.kind == HW_MOVE && $0.movementLabel == "1" && $0.roadSteps == 0 })
      s.issue(road)
      XCTAssertEqual(s.trail(s.units[id]), [u.pos] + road.route)
      s.undo()
    }
  }
  func testMetal() throws {
    guard let device = MTLCreateSystemDefaultDevice() else { throw XCTSkip("Metal unavailable") }
    let renderer = try TerrainRenderer(device: device)
    renderer.camera.center = Board.point(33031)
    let td = MTLTextureDescriptor.texture2DDescriptor(
      pixelFormat: .bgra8Unorm, width: 640, height: 440, mipmapped: false)
    td.usage = [.renderTarget, .shaderRead]
    td.storageMode = .shared
    let texture = try XCTUnwrap(device.makeTexture(descriptor: td))
    let pass = MTLRenderPassDescriptor()
    pass.colorAttachments[0].texture = texture
    pass.colorAttachments[0].loadAction = .clear
    pass.colorAttachments[0].storeAction = .store
    let cmd = try XCTUnwrap(renderer.queue.makeCommandBuffer())
    renderer.render(cmd, pass, size: CGSize(width: 640, height: 440), scale: 1)
    cmd.commit()
    cmd.waitUntilCompleted()
    XCTAssertEqual(cmd.status, .completed)
    var data = [UInt32](repeating: 0, count: 640 * 440)
    texture.getBytes(
      &data, bytesPerRow: 4 * 640, from: MTLRegionMake2D(0, 0, 640, 440), mipmapLevel: 0)
    XCTAssertGreaterThan(Set(data).count, 50)
    XCTAssertTrue(data.contains(0xffff_ba36), "Gold roads missing")
    XCTAssertTrue(data.contains(0xff10_668e), "Blue rivers missing")
  }
}
